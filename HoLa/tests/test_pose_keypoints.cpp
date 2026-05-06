// tests/test_pose_keypoints.cpp - 人体姿态关键点测试
#include "test_framework.h"
#include "hola/cv/pose_keypoints.h"

using namespace hola;
using namespace hola::cv;

// 构造一个简单的站立姿态
static PoseResult make_standing_pose() {
    PoseResult pose;
    pose.score = 0.9f;
    // 头部
    pose.keypoints[0]  = {100, 20,  0.95f, true};  // Nose
    pose.keypoints[1]  = {95,  15,  0.90f, true};  // LeftEye
    pose.keypoints[2]  = {105, 15,  0.90f, true};  // RightEye
    pose.keypoints[3]  = {88,  18,  0.85f, true};  // LeftEar
    pose.keypoints[4]  = {112, 18,  0.85f, true};  // RightEar
    // 上身
    pose.keypoints[5]  = {80,  60,  0.92f, true};  // LeftShoulder
    pose.keypoints[6]  = {120, 60,  0.92f, true};  // RightShoulder
    pose.keypoints[7]  = {70,  100, 0.88f, true};  // LeftElbow
    pose.keypoints[8]  = {130, 100, 0.88f, true};  // RightElbow
    pose.keypoints[9]  = {65,  130, 0.80f, true};  // LeftWrist
    pose.keypoints[10] = {135, 130, 0.80f, true};  // RightWrist
    // 下身
    pose.keypoints[11] = {85,  140, 0.90f, true};  // LeftHip
    pose.keypoints[12] = {115, 140, 0.90f, true};  // RightHip
    pose.keypoints[13] = {82,  190, 0.85f, true};  // LeftKnee
    pose.keypoints[14] = {118, 190, 0.85f, true};  // RightKnee
    pose.keypoints[15] = {80,  240, 0.82f, true};  // LeftAnkle
    pose.keypoints[16] = {120, 240, 0.82f, true};  // RightAnkle
    return pose;
}

// ---- PoseResult 构造与 bounding_box ----

TEST(pose_keypoints_bounding_box) {
    auto pose = make_standing_pose();
    auto bb = pose.bounding_box();

    // 最小x=65(LeftWrist), 最小y=15(LeftEye)
    // 最大x=135(RightWrist), 最大y=240(ankles)
    ASSERT_NEAR(bb.left(), 65.0f, 0.01f);
    ASSERT_NEAR(bb.top(), 15.0f, 0.01f);
    ASSERT_NEAR(bb.width(), 70.0f, 0.01f);   // 135 - 65
    ASSERT_NEAR(bb.height(), 225.0f, 0.01f);  // 240 - 15
    return true;
}

TEST(pose_keypoints_bounding_box_no_visible) {
    PoseResult pose;
    // 所有点默认 visible=false
    auto bb = pose.bounding_box();
    ASSERT_NEAR(bb.width(), 0.0f, 0.01f);
    ASSERT_NEAR(bb.height(), 0.0f, 0.01f);
    return true;
}

TEST(pose_keypoints_bounding_box_partial) {
    PoseResult pose;
    pose.keypoints[0] = {10, 20, 0.9f, true};
    pose.keypoints[5] = {30, 50, 0.8f, true};
    auto bb = pose.bounding_box();
    ASSERT_NEAR(bb.left(), 10.0f, 0.01f);
    ASSERT_NEAR(bb.top(), 20.0f, 0.01f);
    ASSERT_NEAR(bb.width(), 20.0f, 0.01f);
    ASSERT_NEAR(bb.height(), 30.0f, 0.01f);
    return true;
}

// ---- is_valid ----

TEST(pose_keypoints_is_valid_full) {
    auto pose = make_standing_pose();
    ASSERT_TRUE(pose.is_valid()); // 17个可见点 >= 5
    return true;
}

TEST(pose_keypoints_is_valid_exactly_5) {
    PoseResult pose;
    for (i32 i = 0; i < 5; ++i) {
        pose.keypoints[i] = {static_cast<f32>(i * 10), 0, 0.9f, true};
    }
    ASSERT_TRUE(pose.is_valid());
    return true;
}

TEST(pose_keypoints_is_valid_too_few) {
    PoseResult pose;
    for (i32 i = 0; i < 4; ++i) {
        pose.keypoints[i] = {static_cast<f32>(i * 10), 0, 0.9f, true};
    }
    ASSERT_TRUE(!pose.is_valid()); // 4 < 5
    return true;
}

TEST(pose_keypoints_is_valid_empty) {
    PoseResult pose;
    ASSERT_TRUE(!pose.is_valid());
    return true;
}

// ---- PoseSkeleton connections ----

TEST(pose_keypoints_skeleton_connections) {
    auto conns = PoseSkeleton::connections();
    // COCO标准骨架有18条连接
    ASSERT_EQ(static_cast<i32>(conns.size()), 18);

    // 验证第一条连接是 Nose -> LeftEye
    ASSERT_TRUE(conns[0].first == BodyKeypoint::Nose);
    ASSERT_TRUE(conns[0].second == BodyKeypoint::LeftEye);

    // 所有连接的关键点索引应在有效范围内
    for (auto& [a, b] : conns) {
        ASSERT_TRUE(static_cast<i32>(a) >= 0 && static_cast<i32>(a) < 17);
        ASSERT_TRUE(static_cast<i32>(b) >= 0 && static_cast<i32>(b) < 17);
    }
    return true;
}

// ---- interpolate_pose ----

TEST(pose_keypoints_interpolate_midpoint) {
    PoseResult a;
    PoseResult b;
    a.score = 0.8f;
    b.score = 1.0f;

    for (i32 i = 0; i < 17; ++i) {
        a.keypoints[i] = {0.0f, 0.0f, 0.5f, true};
        b.keypoints[i] = {100.0f, 200.0f, 1.0f, true};
    }

    auto mid = interpolate_pose(a, b, 0.5f);

    ASSERT_NEAR(mid.score, 0.9f, 0.01f);
    for (i32 i = 0; i < 17; ++i) {
        ASSERT_NEAR(mid.keypoints[i].x, 50.0f, 0.01f);
        ASSERT_NEAR(mid.keypoints[i].y, 100.0f, 0.01f);
        ASSERT_NEAR(mid.keypoints[i].confidence, 0.75f, 0.01f);
        ASSERT_TRUE(mid.keypoints[i].visible);
    }
    return true;
}

TEST(pose_keypoints_interpolate_t0) {
    auto a = make_standing_pose();
    PoseResult b;
    b.score = 0.5f;
    for (i32 i = 0; i < 17; ++i)
        b.keypoints[i] = {0, 0, 0, true};

    auto result = interpolate_pose(a, b, 0.0f);
    ASSERT_NEAR(result.score, a.score, 0.01f);
    ASSERT_NEAR(result.keypoints[0].x, a.keypoints[0].x, 0.01f);
    ASSERT_NEAR(result.keypoints[0].y, a.keypoints[0].y, 0.01f);
    return true;
}

TEST(pose_keypoints_interpolate_t1) {
    PoseResult a;
    a.score = 0.5f;
    for (i32 i = 0; i < 17; ++i)
        a.keypoints[i] = {0, 0, 0, true};

    auto b = make_standing_pose();
    auto result = interpolate_pose(a, b, 1.0f);
    ASSERT_NEAR(result.score, b.score, 0.01f);
    ASSERT_NEAR(result.keypoints[0].x, b.keypoints[0].x, 0.01f);
    ASSERT_NEAR(result.keypoints[0].y, b.keypoints[0].y, 0.01f);
    return true;
}

TEST(pose_keypoints_interpolate_visibility) {
    PoseResult a, b;
    a.score = 1.0f;
    b.score = 1.0f;
    // 点0: a可见, b不可见 -> 插值不可见
    a.keypoints[0] = {10, 20, 0.9f, true};
    b.keypoints[0] = {30, 40, 0.8f, false};
    // 点1: 两端都可见 -> 插值可见
    a.keypoints[1] = {10, 20, 0.9f, true};
    b.keypoints[1] = {30, 40, 0.8f, true};

    auto mid = interpolate_pose(a, b, 0.5f);
    ASSERT_TRUE(!mid.keypoints[0].visible);
    ASSERT_TRUE(mid.keypoints[1].visible);
    return true;
}
