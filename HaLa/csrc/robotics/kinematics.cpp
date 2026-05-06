#include "../include/hala_runtime.h"
#include "../include/hala_linalg.h"
#include "../include/hala_numeric.h"
#include <cmath>
#include <cstring>

extern "C" {

typedef struct {
    double d, theta, a, alpha;
} hala_dh_params_t;

typedef struct {
    int n_joints;
    hala_dh_params_t* params;
    double* joint_limits_min;
    double* joint_limits_max;
} hala_robot_chain_t;

int hala_robotics_forward_kinematics_dh(
    const hala_dh_params_t* dh_params,
    const double* joint_angles,
    int n_joints,
    double* transform_matrix
) {
    if (!dh_params || !joint_angles || !transform_matrix || n_joints <= 0) {
        return -1;
    }

    double T[16];
    for (int i = 0; i < 16; i++) {
        T[i] = (i % 5 == 0) ? 1.0 : 0.0;
    }

    double Ti[16];
    for (int i = 0; i < n_joints; i++) {
        double d = dh_params[i].d;
        double theta = dh_params[i].theta + joint_angles[i];
        double a = dh_params[i].a;
        double alpha = dh_params[i].alpha;

        double ct = cos(theta), st = sin(theta);
        double ca = cos(alpha), sa = sin(alpha);

        Ti[0] = ct; Ti[1] = -st*ca; Ti[2] = st*sa;  Ti[3] = a*ct;
        Ti[4] = st; Ti[5] = ct*ca;  Ti[6] = -ct*sa; Ti[7] = a*st;
        Ti[8] = 0;  Ti[9] = sa;     Ti[10] = ca;    Ti[11] = d;
        Ti[12] = 0; Ti[13] = 0;     Ti[14] = 0;     Ti[15] = 1;

        double T_new[16];
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                T_new[r*4 + c] = 0;
                for (int k = 0; k < 4; k++) {
                    T_new[r*4 + c] += T[r*4 + k] * Ti[k*4 + c];
                }
            }
        }
        memcpy(T, T_new, 16 * sizeof(double));
    }

    memcpy(transform_matrix, T, 16 * sizeof(double));
    return 0;
}

int hala_robotics_jacobian_geometric(
    const hala_dh_params_t* dh_params,
    const double* joint_angles,
    int n_joints,
    double* jacobian
) {
    if (!dh_params || !joint_angles || !jacobian || n_joints <= 0) {
        return -1;
    }

    double T_end[16];
    hala_robotics_forward_kinematics_dh(dh_params, joint_angles, n_joints, T_end);
    double p_end[3] = {T_end[3], T_end[7], T_end[11]};

    double* T_i = (double*)malloc(n_joints * 16 * sizeof(double));
    if (!T_i) return -2;

    for (int i = 0; i < n_joints; i++) {
        hala_robotics_forward_kinematics_dh(dh_params, joint_angles, i+1, &T_i[i*16]);
    }

    for (int i = 0; i < n_joints; i++) {
        double* Ti = &T_i[i*16];
        double z_i[3] = {Ti[2], Ti[6], Ti[10]};
        double p_i[3] = {Ti[3], Ti[7], Ti[11]};

        double dp[3] = {p_end[0] - p_i[0], p_end[1] - p_i[1], p_end[2] - p_i[2]};

        jacobian[i] = z_i[1]*dp[2] - z_i[2]*dp[1];
        jacobian[n_joints + i] = z_i[2]*dp[0] - z_i[0]*dp[2];
        jacobian[2*n_joints + i] = z_i[0]*dp[1] - z_i[1]*dp[0];
        jacobian[3*n_joints + i] = z_i[0];
        jacobian[4*n_joints + i] = z_i[1];
        jacobian[5*n_joints + i] = z_i[2];
    }

    free(T_i);
    return 0;
}

int hala_robotics_inverse_kinematics_numerical(
    const hala_dh_params_t* dh_params,
    int n_joints,
    const double* target_pose,
    double* joint_angles,
    int max_iter,
    double tolerance
) {
    if (!dh_params || !target_pose || !joint_angles || n_joints <= 0) {
        return -1;
    }

    double* J = (double*)malloc(6 * n_joints * sizeof(double));
    double* dq = (double*)malloc(n_joints * sizeof(double));
    double* T_current = (double*)malloc(16 * sizeof(double));

    if (!J || !dq || !T_current) {
        free(J); free(dq); free(T_current);
        return -2;
    }

    for (int iter = 0; iter < max_iter; iter++) {
        hala_robotics_forward_kinematics_dh(dh_params, joint_angles, n_joints, T_current);

        double error[6];
        error[0] = target_pose[0] - T_current[3];
        error[1] = target_pose[1] - T_current[7];
        error[2] = target_pose[2] - T_current[11];
        error[3] = error[4] = error[5] = 0.0;

        double err_norm = sqrt(error[0]*error[0] + error[1]*error[1] + error[2]*error[2]);
        if (err_norm < tolerance) {
            free(J); free(dq); free(T_current);
            return iter;
        }

        hala_robotics_jacobian_geometric(dh_params, joint_angles, n_joints, J);

        for (int i = 0; i < n_joints; i++) {
            dq[i] = 0;
            for (int j = 0; j < 3; j++) {
                dq[i] += J[j*n_joints + i] * error[j];
            }
            dq[i] *= 0.1;
        }

        for (int i = 0; i < n_joints; i++) {
            joint_angles[i] += dq[i];
        }
    }

    free(J); free(dq); free(T_current);
    return -3;
}

}
