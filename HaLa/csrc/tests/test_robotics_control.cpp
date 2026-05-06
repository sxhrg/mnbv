#include "../include/hala_robotics_core.h"
#include "../include/hala_control_core.h"
#include <stdio.h>
#include <math.h>

int test_forward_kinematics() {
    printf("Testing Forward Kinematics...\n");

    hala_dh_params_t dh[3] = {
        {0.0, 0.0, 0.5, 0.0},
        {0.0, 0.0, 0.5, 0.0},
        {0.0, 0.0, 0.3, 0.0}
    };

    double q[3] = {0.0, M_PI/4, -M_PI/4};
    double T[16];

    int result = hala_robotics_forward_kinematics_dh(dh, q, 3, T);

    if (result == 0) {
        printf("  End-effector position: [%.3f, %.3f, %.3f]\n", T[3], T[7], T[11]);
        printf("  PASS\n");
        return 0;
    } else {
        printf("  FAIL\n");
        return -1;
    }
}

int test_pid_controller() {
    printf("Testing PID Controller...\n");

    hala_pid_controller_t pid;
    int result = hala_control_pid_init(&pid, 1.0, 0.1, 0.05, 0.01, -10.0, 10.0);

    if (result != 0) {
        printf("  FAIL: Init failed\n");
        return -1;
    }

    double output;
    result = hala_control_pid_compute(&pid, 100.0, 95.0, &output);

    if (result == 0) {
        printf("  Control output: %.3f\n", output);
        printf("  PASS\n");
        return 0;
    } else {
        printf("  FAIL\n");
        return -1;
    }
}

int test_trajectory_trapezoidal() {
    printf("Testing Trapezoidal Trajectory...\n");

    double pos, vel, acc;
    int result = hala_robotics_trajectory_trapezoidal(0.0, 1.0, 0.5, 1.0, 0.5, &pos, &vel, &acc);

    if (result == 0) {
        printf("  At t=0.5s: pos=%.3f, vel=%.3f, acc=%.3f\n", pos, vel, acc);
        printf("  PASS\n");
        return 0;
    } else {
        printf("  FAIL\n");
        return -1;
    }
}

int test_collision_detection() {
    printf("Testing Collision Detection...\n");

    hala_sphere_t s1 = {{0.0, 0.0, 0.0}, 1.0};
    hala_sphere_t s2 = {{1.5, 0.0, 0.0}, 1.0};

    double penetration;
    int result = hala_robotics_collision_sphere_sphere(&s1, &s2, &penetration);

    if (result == 1) {
        printf("  Collision detected, penetration: %.3f\n", penetration);
        printf("  PASS\n");
        return 0;
    } else if (result == 0) {
        printf("  No collision (expected collision)\n");
        printf("  FAIL\n");
        return -1;
    } else {
        printf("  FAIL: Error\n");
        return -1;
    }
}

int test_state_space() {
    printf("Testing State-Space Control...\n");

    hala_state_space_t ss;
    int result = hala_control_state_space_init(&ss, 2, 1, 1);

    if (result != 0) {
        printf("  FAIL: Init failed\n");
        return -1;
    }

    ss.A[0] = 0.0; ss.A[1] = 1.0;
    ss.A[2] = -1.0; ss.A[3] = -0.5;
    ss.B[0] = 0.0; ss.B[1] = 1.0;
    ss.C[0] = 1.0; ss.C[1] = 0.0;

    double u[1] = {0.1};
    double y[1];

    result = hala_control_state_space_step(&ss, u, 0.01, y);

    hala_control_state_space_free(&ss);

    if (result == 0) {
        printf("  Output: %.3f\n", y[0]);
        printf("  PASS\n");
        return 0;
    } else {
        printf("  FAIL\n");
        return -1;
    }
}

int main() {
    printf("=== HaLa Robotics and Control System Tests ===\n\n");

    int failures = 0;

    failures += (test_forward_kinematics() != 0);
    printf("\n");

    failures += (test_pid_controller() != 0);
    printf("\n");

    failures += (test_trajectory_trapezoidal() != 0);
    printf("\n");

    failures += (test_collision_detection() != 0);
    printf("\n");

    failures += (test_state_space() != 0);
    printf("\n");

    printf("=== Test Summary ===\n");
    printf("Total tests: 5\n");
    printf("Passed: %d\n", 5 - failures);
    printf("Failed: %d\n", failures);

    return failures;
}
