/**
 * test_image_api.c - Smoke tests for the integrated image/pixel/I-O surface
 */
#include "../include/hala.h"
#include "hala_test.h"

TEST(pixel_rgb_lab_roundtrip) {
    hala_pixel_t src = hala_pixel_rgb(0.15, 0.40, 0.80);
    hala_pixel_t lab = hala_pixel_convert(&src, HALA_CS_LAB);
    hala_pixel_t rt = hala_pixel_convert(&lab, HALA_CS_RGB);

    ASSERT_EQ(lab.colorspace, HALA_CS_LAB);
    ASSERT_TRUE(hala_pixel_approx_equal(&src, &rt, 1e-4));
    PASS();
}

TEST(umbrella_exposes_filter_geom_segment) {
    hala_geom_transform_t ident = hala_geom_identity();
    int64_t shape[] = {2, 2};
    double data[] = {0.0, 0.0, 1.0, 1.0};
    hala_array_t* img = hala_array_from_data(data, 2, shape, HALA_F64);
    hala_array_t* kernel = NULL;
    hala_array_t* binary = NULL;

    ASSERT_EQ(ident.type, HALA_GEOM_IDENTITY);

    ASSERT_NOT_NULL(img);
    kernel = hala_kernel_gaussian_1d(3, 1.0);
    ASSERT_NOT_NULL(kernel);
    ASSERT_EQ_I64(kernel->size, 3);

    binary = hala_threshold(img, 0.5, 1.0, HALA_THRESH_BINARY);
    ASSERT_NOT_NULL(binary);
    ASSERT_NEAR(hala_array_get_f64(binary, 0), 0.0, 1e-12);
    ASSERT_NEAR(hala_array_get_f64(binary, 3), 1.0, 1e-12);

    hala_array_decref(binary);
    hala_array_decref(kernel);
    hala_array_decref(img);
    PASS();
}

TEST(qoi_roundtrip_supports_u8_buffers) {
    hala_pixel_t color_a = hala_pixel_rgba(1.0, 0.0, 0.0, 1.0);
    hala_pixel_t color_b = hala_pixel_rgba(0.0, 0.5, 1.0, 0.25);
    hala_image_obj_t* img = hala_image_create_checkerboard(4, 4, 1, &color_a, &color_b);
    hala_array_t* u8 = NULL;
    hala_image_obj_t* u8_img = NULL;
    uint8_t* encoded = NULL;
    size_t encoded_len = 0;
    hala_image_obj_t* roundtrip = NULL;

    ASSERT_NOT_NULL(img);
    ASSERT_EQ(img->data->dtype, HALA_F64);

    u8 = hala_image_to_u8(img->data);
    ASSERT_NOT_NULL(u8);
    ASSERT_EQ(u8->dtype, HALA_U8);

    u8_img = hala_image_obj_create(u8, img->colorspace);
    ASSERT_NOT_NULL(u8_img);

    ASSERT_EQ(hala_image_write_memory(u8_img, HALA_IMG_FMT_QOI, &encoded, &encoded_len), HALA_OK);
    ASSERT_NOT_NULL(encoded);
    ASSERT_TRUE(encoded_len > 0);

    roundtrip = hala_image_read_memory(encoded, encoded_len, HALA_IMG_FMT_QOI);
    ASSERT_NOT_NULL(roundtrip);
    ASSERT_EQ(roundtrip->colorspace, HALA_CS_RGBA);
    ASSERT_EQ_I64(hala_image_obj_width(roundtrip), 4);
    ASSERT_EQ_I64(hala_image_obj_height(roundtrip), 4);
    ASSERT_EQ(hala_image_obj_channels(roundtrip), 4);

    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 0), 1.0, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 1), 0.0, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 2), 0.0, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 3), 1.0, 1.5 / 255.0);

    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 4), 0.0, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 5), 0.5, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 6), 1.0, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 7), 0.25, 1.5 / 255.0);

    hala_image_obj_decref(roundtrip);
    hala_free(encoded);
    hala_image_obj_decref(u8_img);
    hala_array_decref(u8);
    hala_image_obj_decref(img);
    PASS();
}

TEST(image_filter_workspaces_flow_through_shared_memory_stats) {
    int64_t shape[] = {5, 5};
    double data[] = {
        0.0, 0.0, 1.0, 0.0, 0.0,
        0.0, 1.0, 1.0, 1.0, 0.0,
        1.0, 1.0, 1.0, 1.0, 1.0,
        0.0, 1.0, 1.0, 1.0, 0.0,
        0.0, 0.0, 1.0, 0.0, 0.0
    };
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* img = NULL;
    hala_array_t* kernel = NULL;
    hala_conv_obj_t* conv = NULL;
    hala_array_t* smoothed = NULL;
    hala_array_t* binary = NULL;
    hala_array_t* skeleton = NULL;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    img = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(img);

    kernel = hala_kernel_gaussian_1d(3, 1.0);
    ASSERT_NOT_NULL(kernel);

    conv = hala_conv_obj_create_separable(kernel, kernel, 0);
    ASSERT_NOT_NULL(conv);

    smoothed = hala_conv_obj_apply(conv, img);
    ASSERT_NOT_NULL(smoothed);

    binary = hala_threshold(smoothed, 0.35, 1.0, HALA_THRESH_BINARY);
    ASSERT_NOT_NULL(binary);

    skeleton = hala_skeletonize(binary);
    ASSERT_NOT_NULL(skeleton);
    ASSERT_NEAR(hala_array_get_f64(skeleton, 12), 1.0, 1e-12);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_array_decref(skeleton);
    hala_array_decref(binary);
    hala_array_decref(smoothed);
    hala_conv_obj_free(conv);
    hala_array_decref(kernel);
    hala_array_decref(img);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(image_feature_pipeline_allocations_flow_through_shared_memory_stats) {
    int64_t shape[] = {8, 8};
    double data[] = {
        0.0, 0.0, 0.0,   0.0,   0.0,   0.0, 0.0, 0.0,
        0.0, 0.0, 0.0, 255.0, 255.0,   0.0, 0.0, 0.0,
        0.0, 0.0, 0.0, 255.0, 255.0,   0.0, 0.0, 0.0,
        0.0,255.0,255.0,255.0,255.0, 255.0,255.0,0.0,
        0.0,255.0,255.0,255.0,255.0, 255.0,255.0,0.0,
        0.0, 0.0, 0.0, 255.0, 255.0,   0.0, 0.0, 0.0,
        0.0, 0.0, 0.0, 255.0, 255.0,   0.0, 0.0, 0.0,
        0.0, 0.0, 0.0,   0.0,   0.0,   0.0, 0.0, 0.0
    };
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* img = NULL;
    hala_array_t* edges = NULL;
    hala_keypoint_archive_t* detected = NULL;
    hala_keypoint_archive_t* keypoints = NULL;
    hala_descriptor_set_t* descriptors = NULL;
    hala_match_set_t* matches = NULL;
    hala_keypoint_t kp;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    img = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(img);

    edges = hala_canny_full(img, 1.0, 20.0, 40.0);
    ASSERT_NOT_NULL(edges);

    detected = hala_shi_tomasi(img, 16, 0.01, 1.0, 3);
    ASSERT_NOT_NULL(detected);

    keypoints = hala_keypoint_archive_create(2);
    ASSERT_NOT_NULL(keypoints);
    memset(&kp, 0, sizeof(kp));
    kp.x = 3.0;
    kp.y = 3.0;
    kp.response = 1.0;
    ASSERT_EQ(hala_keypoint_archive_add(keypoints, &kp), HALA_OK);
    kp.x = 4.0;
    kp.y = 4.0;
    ASSERT_EQ(hala_keypoint_archive_add(keypoints, &kp), HALA_OK);

    descriptors = hala_brief_descriptors(img, keypoints, 5, 32);
    ASSERT_NOT_NULL(descriptors);
    ASSERT_EQ_I64(descriptors->count, keypoints->count);
    ASSERT_TRUE(descriptors->dim > 0);

    matches = hala_match_bruteforce(descriptors, descriptors);
    ASSERT_NOT_NULL(matches);
    ASSERT_EQ_I64(matches->count, descriptors->count);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_match_set_free(matches);
    hala_descriptor_set_free(descriptors);
    hala_keypoint_archive_free(detected);
    hala_keypoint_archive_free(keypoints);
    hala_array_decref(edges);
    hala_array_decref(img);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(tga_roundtrip_flows_through_shared_memory_stats) {
    hala_pixel_t color_a = hala_pixel_rgba(1.0, 0.0, 0.0, 1.0);
    hala_pixel_t color_b = hala_pixel_rgba(0.0, 0.5, 1.0, 0.25);
    hala_image_obj_t* img = NULL;
    hala_array_t* u8 = NULL;
    hala_image_obj_t* u8_img = NULL;
    uint8_t* encoded = NULL;
    size_t encoded_len = 0;
    hala_image_obj_t* roundtrip = NULL;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    img = hala_image_create_checkerboard(4, 4, 1, &color_a, &color_b);
    ASSERT_NOT_NULL(img);

    u8 = hala_image_to_u8(img->data);
    ASSERT_NOT_NULL(u8);

    u8_img = hala_image_obj_create(u8, img->colorspace);
    ASSERT_NOT_NULL(u8_img);

    ASSERT_EQ(hala_image_write_memory(u8_img, HALA_IMG_FMT_TGA, &encoded, &encoded_len), HALA_OK);
    ASSERT_NOT_NULL(encoded);
    ASSERT_TRUE(encoded_len > 0);

    roundtrip = hala_image_read_memory(encoded, encoded_len, HALA_IMG_FMT_TGA);
    ASSERT_NOT_NULL(roundtrip);
    ASSERT_EQ(roundtrip->colorspace, HALA_CS_RGBA);
    ASSERT_EQ_I64(hala_image_obj_width(roundtrip), 4);
    ASSERT_EQ_I64(hala_image_obj_height(roundtrip), 4);
    ASSERT_EQ(hala_image_obj_channels(roundtrip), 4);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 0), 1.0, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 5), 0.5, 1.5 / 255.0);
    ASSERT_NEAR(hala_array_get_f64(roundtrip->data, 6), 1.0, 1.5 / 255.0);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_image_obj_decref(roundtrip);
    hala_free(encoded);
    hala_image_obj_decref(u8_img);
    hala_array_decref(u8);
    hala_image_obj_decref(img);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(geom_coordinate_map_flows_through_shared_memory_stats) {
    hala_geom_transform_t translate = hala_geom_translate(1.0, 0.0);
    int64_t shape[] = {2, 2};
    double data[] = {1.0, 2.0, 3.0, 4.0};
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* src = NULL;
    hala_coord_map_t* map = NULL;
    hala_array_t* dst = NULL;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    src = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(src);

    map = hala_coord_map_build(&translate, 2, 2, 2, 2);
    ASSERT_NOT_NULL(map);
    ASSERT_NOT_NULL(map->map_x);
    ASSERT_NOT_NULL(map->map_y);

    dst = hala_coord_map_apply(map, src, HALA_INTERP_NEAREST, HALA_BORDER_CLAMP);
    ASSERT_NOT_NULL(dst);
    ASSERT_NEAR(hala_array_get_f64(dst, 0), 1.0, 1e-12);
    ASSERT_NEAR(hala_array_get_f64(dst, 1), 1.0, 1e-12);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_array_decref(dst);
    hala_coord_map_free(map);
    hala_array_decref(src);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(registration_and_multiband_blending_flow_through_shared_memory_stats) {
    int64_t shape[] = {4, 4};
    double left_data[] = {
        1.0, 1.0, 1.0, 1.0,
        1.0, 1.0, 1.0, 1.0,
        1.0, 1.0, 1.0, 1.0,
        1.0, 1.0, 1.0, 1.0
    };
    double right_data[] = {
        3.0, 3.0, 3.0, 3.0,
        3.0, 3.0, 3.0, 3.0,
        3.0, 3.0, 3.0, 3.0,
        3.0, 3.0, 3.0, 3.0
    };
    double mask_data[] = {
        1.0, 1.0, 0.0, 0.0,
        1.0, 1.0, 0.0, 0.0,
        1.0, 1.0, 0.0, 0.0,
        1.0, 1.0, 0.0, 0.0
    };
    double src_pts[] = {0.0, 0.0, 3.0, 0.0, 3.0, 3.0, 0.0, 3.0};
    double dst_pts[] = {1.0, 0.0, 4.0, 0.0, 4.0, 3.0, 1.0, 3.0};
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* left = NULL;
    hala_array_t* right = NULL;
    hala_array_t* mask = NULL;
    hala_array_t* blended = NULL;
    hala_registration_result_t reg;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    left = hala_array_from_data(left_data, 2, shape, HALA_F64);
    right = hala_array_from_data(right_data, 2, shape, HALA_F64);
    mask = hala_array_from_data(mask_data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(left);
    ASSERT_NOT_NULL(right);
    ASSERT_NOT_NULL(mask);

    reg = hala_ransac_homography(src_pts, dst_pts, 4, 0.25, 16);
    ASSERT_TRUE(reg.inlier_count >= 4);
    ASSERT_NEAR(reg.tx, 1.0, 1e-2);
    ASSERT_NEAR(reg.ty, 0.0, 1e-1);

    blended = hala_blend_multiband(left, right, mask, 3);
    ASSERT_NOT_NULL(blended);
    ASSERT_TRUE(hala_array_get_f64(blended, 0) >= 1.0);
    ASSERT_TRUE(hala_array_get_f64(blended, 0) <= 3.0);
    ASSERT_TRUE(hala_array_get_f64(blended, 3) >= 1.0);
    ASSERT_TRUE(hala_array_get_f64(blended, 3) <= 3.0);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_array_decref(blended);
    hala_array_decref(mask);
    hala_array_decref(right);
    hala_array_decref(left);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(image_segmentation_and_contour_workspaces_flow_through_shared_memory_stats) {
    int64_t shape[] = {6, 6};
    double binary_data[] = {
        0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 1.0, 0.0, 1.0, 0.0,
        0.0, 1.0, 1.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 0.0, 1.0, 0.0,
        0.0, 1.0, 1.0, 1.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 0.0, 0.0, 0.0
    };
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* binary = NULL;
    hala_array_t* labels = NULL;
    hala_region_props_t* props = NULL;
    hala_contour_set_t* contours = NULL;
    hala_contour_t* approx = NULL;
    hala_contour_t* hull = NULL;
    hala_array_t* filtered = NULL;
    int32_t num_labels = 0;
    int32_t prop_count = 0;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    binary = hala_array_from_data(binary_data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(binary);

    labels = hala_connected_components(binary, 8, &num_labels);
    ASSERT_NOT_NULL(labels);
    ASSERT_TRUE(num_labels >= 2);

    props = hala_region_props(labels, binary, num_labels, &prop_count);
    ASSERT_NOT_NULL(props);
    ASSERT_EQ(prop_count, num_labels);
    ASSERT_TRUE(props[0].area > 0);

    filtered = hala_filter_by_area(labels, 2, 16);
    ASSERT_NOT_NULL(filtered);

    contours = hala_find_contours(binary);
    ASSERT_NOT_NULL(contours);
    ASSERT_TRUE(contours->count > 0);

    approx = hala_contour_approx(&contours->contours[0], 1.0);
    ASSERT_NOT_NULL(approx);
    ASSERT_TRUE(approx->count > 0);

    hull = hala_convex_hull(&contours->contours[0]);
    ASSERT_NOT_NULL(hull);
    ASSERT_TRUE(hull->count > 0);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_contour_free(hull);
    hala_contour_free(approx);
    hala_contour_set_free(contours);
    hala_region_props_free(props);
    hala_array_decref(filtered);
    hala_array_decref(labels);
    hala_array_decref(binary);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(image_superpixel_and_watershed_workspaces_flow_through_shared_memory_stats) {
    int64_t shape[] = {4, 4};
    double image_data[] = {
        5.0, 5.0, 240.0, 240.0,
        5.0, 5.0, 240.0, 240.0,
        10.0, 10.0, 245.0, 245.0,
        10.0, 10.0, 245.0, 245.0
    };
    double marker_data[] = {
        1.0, 0.0, 0.0, 2.0,
        0.0, 0.0, 0.0, 0.0,
        0.0, 0.0, 0.0, 0.0,
        1.0, 0.0, 0.0, 2.0
    };
    int32_t gt_data[] = {
        1, 1, 2, 2,
        1, 1, 2, 2,
        1, 1, 2, 2,
        1, 1, 2, 2
    };
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* img = NULL;
    hala_array_t* markers = NULL;
    hala_array_t* gt = NULL;
    hala_array_t* watershed = NULL;
    hala_array_t* slic = NULL;
    hala_array_t* kmeans = NULL;
    hala_array_t* meanshift = NULL;
    hala_segment_eval_t eval;

    memset(&eval, 0, sizeof(eval));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    img = hala_array_from_data(image_data, 2, shape, HALA_F64);
    markers = hala_array_from_data(marker_data, 2, shape, HALA_F64);
    gt = hala_array_from_data(gt_data, 2, shape, HALA_I32);
    ASSERT_NOT_NULL(img);
    ASSERT_NOT_NULL(markers);
    ASSERT_NOT_NULL(gt);

    watershed = hala_watershed(img, markers);
    ASSERT_NOT_NULL(watershed);

    slic = hala_slic_superpixels(img, 2, 8.0, 2);
    ASSERT_NOT_NULL(slic);

    kmeans = hala_kmeans_segment(img, 2, 4);
    ASSERT_NOT_NULL(kmeans);

    meanshift = hala_meanshift_segment(img, 1.5, 32.0, 2);
    ASSERT_NOT_NULL(meanshift);

    eval = hala_segment_evaluate(kmeans, gt);
    ASSERT_TRUE(eval.num_segments > 0);
    ASSERT_TRUE(eval.mean_area > 0.0);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_array_decref(meanshift);
    hala_array_decref(kmeans);
    hala_array_decref(slic);
    hala_array_decref(watershed);
    hala_array_decref(gt);
    hala_array_decref(markers);
    hala_array_decref(img);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(geom_video_ops_flow_through_shared_memory_stats) {
    int64_t shape[] = {4, 2, 2};
    double frames_data[] = {
        0.0, 1.0,
        2.0, 3.0,

        1.0, 2.0,
        3.0, 4.0,

        2.0, 3.0,
        4.0, 5.0,

        3.0, 4.0,
        5.0, 6.0
    };
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* frames = NULL;
    hala_array_t* median = NULL;
    hala_array_t* energy = NULL;
    hala_array_t* keyframes = NULL;
    const int32_t* keyframe_idx = NULL;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    frames = hala_array_from_data(frames_data, 3, shape, HALA_F64);
    ASSERT_NOT_NULL(frames);

    median = hala_video_temporal_median(frames);
    ASSERT_NOT_NULL(median);
    ASSERT_EQ_I64(median->ndim, 2);
    ASSERT_NEAR(hala_array_get_f64(median, 0), 1.5, 1e-12);
    ASSERT_NEAR(hala_array_get_f64(median, 3), 4.5, 1e-12);

    energy = hala_video_motion_energy(frames);
    ASSERT_NOT_NULL(energy);
    ASSERT_EQ(energy->dtype, HALA_U8);

    keyframes = hala_video_summary_keyframes(frames, 2);
    ASSERT_NOT_NULL(keyframes);
    ASSERT_EQ_I64(keyframes->size, 2);
    keyframe_idx = (const int32_t*)keyframes->data;
    ASSERT_NOT_NULL(keyframe_idx);
    ASSERT_TRUE(keyframe_idx[0] >= 0);
    ASSERT_TRUE(keyframe_idx[1] < 4);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_array_decref(keyframes);
    hala_array_decref(energy);
    hala_array_decref(median);
    hala_array_decref(frames);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

int main(void) {
    hala_init();

    TEST_SUITE_BEGIN("hala_image_api");

    RUN_TEST(pixel_rgb_lab_roundtrip);
    RUN_TEST(umbrella_exposes_filter_geom_segment);
    RUN_TEST(qoi_roundtrip_supports_u8_buffers);
    RUN_TEST(image_filter_workspaces_flow_through_shared_memory_stats);
    RUN_TEST(image_feature_pipeline_allocations_flow_through_shared_memory_stats);
    RUN_TEST(tga_roundtrip_flows_through_shared_memory_stats);
    RUN_TEST(geom_coordinate_map_flows_through_shared_memory_stats);
    RUN_TEST(image_segmentation_and_contour_workspaces_flow_through_shared_memory_stats);
    RUN_TEST(image_superpixel_and_watershed_workspaces_flow_through_shared_memory_stats);
    RUN_TEST(geom_video_ops_flow_through_shared_memory_stats);
    RUN_TEST(registration_and_multiband_blending_flow_through_shared_memory_stats);

    TEST_SUITE_END();

    hala_shutdown();
    return g_tests_failed > 0 ? 1 : 0;
}
