#include "../include/hala.h"
#include "hala_test.h"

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

    hala_init();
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
    hala_keypoint_archive_free(keypoints);
    hala_keypoint_archive_free(detected);
    hala_array_decref(edges);
    hala_array_decref(img);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);

    hala_shutdown();
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("image_feature_topic03");
    RUN_TEST(image_feature_pipeline_allocations_flow_through_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
