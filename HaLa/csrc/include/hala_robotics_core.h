#ifndef HALA_ROBOTICS_CORE_H
#define HALA_ROBOTICS_CORE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double d, theta, a, alpha;
} hala_dh_params_t;

typedef struct {
    int n_joints;
    hala_dh_params_t* params;
    double* joint_limits_min;
    double* joint_limits_max;
} hala_robot_chain_t;

typedef struct {
    double mass;
    double inertia[9];
    double com[3];
} hala_link_properties_t;

typedef struct {
    double center[3];
    double radius;
} hala_sphere_t;

typedef struct {
    double min[3];
    double max[3];
} hala_aabb_t;

int hala_robotics_forward_kinematics_dh(
    const hala_dh_params_t* dh_params,
    const double* joint_angles,
    int n_joints,
    double* transform_matrix
);

int hala_robotics_jacobian_geometric(
    const hala_dh_params_t* dh_params,
    const double* joint_angles,
    int n_joints,
    double* jacobian
);

int hala_robotics_inverse_kinematics_numerical(
    const hala_dh_params_t* dh_params,
    int n_joints,
    const double* target_pose,
    double* joint_angles,
    int max_iter,
    double tolerance
);

int hala_robotics_mass_matrix(
    const hala_link_properties_t* links,
    const double* joint_angles,
    int n_joints,
    double* M
);

int hala_robotics_coriolis_matrix(
    const hala_link_properties_t* links,
    const double* joint_angles,
    const double* joint_velocities,
    int n_joints,
    double* C
);

int hala_robotics_gravity_vector(
    const hala_link_properties_t* links,
    const double* joint_angles,
    int n_joints,
    const double* gravity,
    double* G
);

int hala_robotics_forward_dynamics(
    const hala_link_properties_t* links,
    const double* joint_angles,
    const double* joint_velocities,
    const double* joint_torques,
    int n_joints,
    const double* gravity,
    double* joint_accelerations
);

int hala_robotics_inverse_dynamics(
    const hala_link_properties_t* links,
    const double* joint_angles,
    const double* joint_velocities,
    const double* joint_accelerations,
    int n_joints,
    const double* gravity,
    double* joint_torques
);

int hala_robotics_trajectory_polynomial(
    const double* waypoints,
    const double* times,
    int n_waypoints,
    int n_joints,
    double t,
    double* position,
    double* velocity,
    double* acceleration
);

int hala_robotics_trajectory_spline(
    const double* waypoints,
    const double* times,
    int n_waypoints,
    int n_joints,
    double t,
    double* position,
    double* velocity,
    double* acceleration
);

int hala_robotics_trajectory_trapezoidal(
    double q_start,
    double q_end,
    double v_max,
    double a_max,
    double t,
    double* position,
    double* velocity,
    double* acceleration
);

int hala_robotics_collision_sphere_sphere(
    const hala_sphere_t* s1,
    const hala_sphere_t* s2,
    double* penetration_depth
);

int hala_robotics_collision_aabb_aabb(
    const hala_aabb_t* box1,
    const hala_aabb_t* box2
);

int hala_robotics_collision_point_sphere(
    const double* point,
    const hala_sphere_t* sphere
);

int hala_robotics_collision_ray_sphere(
    const double* ray_origin,
    const double* ray_direction,
    const hala_sphere_t* sphere,
    double* t_hit
);

int hala_robotics_distance_point_to_line_segment(
    const double* point,
    const double* seg_start,
    const double* seg_end,
    double* distance,
    double* closest_point
);

#ifdef __cplusplus
}
#endif

#endif
