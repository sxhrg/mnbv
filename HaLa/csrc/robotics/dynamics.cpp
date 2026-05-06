#include "../include/hala_runtime.h"
#include "../include/hala_linalg.h"
#include <cmath>
#include <cstring>

extern "C" {

typedef struct {
    double mass;
    double inertia[9];
    double com[3];
} hala_link_properties_t;

int hala_robotics_mass_matrix(
    const hala_link_properties_t* links,
    const double* joint_angles,
    int n_joints,
    double* M
) {
    if (!links || !joint_angles || !M || n_joints <= 0) {
        return -1;
    }

    memset(M, 0, n_joints * n_joints * sizeof(double));

    for (int i = 0; i < n_joints; i++) {
        for (int j = 0; j < n_joints; j++) {
            double sum = 0.0;
            for (int k = (i > j ? i : j); k < n_joints; k++) {
                sum += links[k].mass;
            }
            M[i * n_joints + j] = sum * cos(joint_angles[i] - joint_angles[j]);
        }
    }

    return 0;
}

int hala_robotics_coriolis_matrix(
    const hala_link_properties_t* links,
    const double* joint_angles,
    const double* joint_velocities,
    int n_joints,
    double* C
) {
    if (!links || !joint_angles || !joint_velocities || !C || n_joints <= 0) {
        return -1;
    }

    memset(C, 0, n_joints * n_joints * sizeof(double));

    for (int i = 0; i < n_joints; i++) {
        for (int j = 0; j < n_joints; j++) {
            double sum = 0.0;
            for (int k = 0; k < n_joints; k++) {
                double c_ijk = 0.0;
                for (int l = (i > j ? i : j); l < n_joints; l++) {
                    c_ijk += -links[l].mass * sin(joint_angles[i] - joint_angles[j]);
                }
                sum += c_ijk * joint_velocities[k];
            }
            C[i * n_joints + j] = sum;
        }
    }

    return 0;
}

int hala_robotics_gravity_vector(
    const hala_link_properties_t* links,
    const double* joint_angles,
    int n_joints,
    const double* gravity,
    double* G
) {
    if (!links || !joint_angles || !G || n_joints <= 0) {
        return -1;
    }

    double g[3] = {0, 0, -9.81};
    if (gravity) {
        memcpy(g, gravity, 3 * sizeof(double));
    }

    for (int i = 0; i < n_joints; i++) {
        G[i] = 0.0;
        for (int j = i; j < n_joints; j++) {
            double g_proj = g[2] * links[j].mass;
            G[i] += g_proj * cos(joint_angles[i]);
        }
    }

    return 0;
}

int hala_robotics_forward_dynamics(
    const hala_link_properties_t* links,
    const double* joint_angles,
    const double* joint_velocities,
    const double* joint_torques,
    int n_joints,
    const double* gravity,
    double* joint_accelerations
) {
    if (!links || !joint_angles || !joint_velocities || !joint_torques ||
        !joint_accelerations || n_joints <= 0) {
        return -1;
    }

    double* M = (double*)malloc(n_joints * n_joints * sizeof(double));
    double* C = (double*)malloc(n_joints * n_joints * sizeof(double));
    double* G = (double*)malloc(n_joints * sizeof(double));
    double* tau_eff = (double*)malloc(n_joints * sizeof(double));

    if (!M || !C || !G || !tau_eff) {
        free(M); free(C); free(G); free(tau_eff);
        return -2;
    }

    hala_robotics_mass_matrix(links, joint_angles, n_joints, M);
    hala_robotics_coriolis_matrix(links, joint_angles, joint_velocities, n_joints, C);
    hala_robotics_gravity_vector(links, joint_angles, n_joints, gravity, G);

    for (int i = 0; i < n_joints; i++) {
        tau_eff[i] = joint_torques[i] - G[i];
        for (int j = 0; j < n_joints; j++) {
            tau_eff[i] -= C[i * n_joints + j] * joint_velocities[j];
        }
    }

    for (int i = 0; i < n_joints; i++) {
        joint_accelerations[i] = 0.0;
        for (int j = 0; j < n_joints; j++) {
            joint_accelerations[i] += tau_eff[j] / (M[i * n_joints + j] + 1e-10);
        }
        joint_accelerations[i] /= n_joints;
    }

    free(M); free(C); free(G); free(tau_eff);
    return 0;
}

int hala_robotics_inverse_dynamics(
    const hala_link_properties_t* links,
    const double* joint_angles,
    const double* joint_velocities,
    const double* joint_accelerations,
    int n_joints,
    const double* gravity,
    double* joint_torques
) {
    if (!links || !joint_angles || !joint_velocities || !joint_accelerations ||
        !joint_torques || n_joints <= 0) {
        return -1;
    }

    double* M = (double*)malloc(n_joints * n_joints * sizeof(double));
    double* C = (double*)malloc(n_joints * n_joints * sizeof(double));
    double* G = (double*)malloc(n_joints * sizeof(double));

    if (!M || !C || !G) {
        free(M); free(C); free(G);
        return -2;
    }

    hala_robotics_mass_matrix(links, joint_angles, n_joints, M);
    hala_robotics_coriolis_matrix(links, joint_angles, joint_velocities, n_joints, C);
    hala_robotics_gravity_vector(links, joint_angles, n_joints, gravity, G);

    for (int i = 0; i < n_joints; i++) {
        joint_torques[i] = G[i];
        for (int j = 0; j < n_joints; j++) {
            joint_torques[i] += M[i * n_joints + j] * joint_accelerations[j];
            joint_torques[i] += C[i * n_joints + j] * joint_velocities[j];
        }
    }

    free(M); free(C); free(G);
    return 0;
}

}
