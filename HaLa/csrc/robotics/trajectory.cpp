#include "../include/hala_runtime.h"
#include <cmath>
#include <cstring>

extern "C" {

int hala_robotics_trajectory_polynomial(
    const double* waypoints,
    const double* times,
    int n_waypoints,
    int n_joints,
    double t,
    double* position,
    double* velocity,
    double* acceleration
) {
    if (!waypoints || !times || !position || n_waypoints < 2 || n_joints <= 0) {
        return -1;
    }

    int segment = -1;
    for (int i = 0; i < n_waypoints - 1; i++) {
        if (t >= times[i] && t <= times[i+1]) {
            segment = i;
            break;
        }
    }

    if (segment < 0) {
        if (t < times[0]) segment = 0;
        else segment = n_waypoints - 2;
    }

    double t0 = times[segment];
    double t1 = times[segment + 1];
    double dt = t1 - t0;
    double tau = (t - t0) / dt;

    double h0 = 2*tau*tau*tau - 3*tau*tau + 1;
    double h1 = -2*tau*tau*tau + 3*tau*tau;
    double h2 = tau*tau*tau - 2*tau*tau + tau;
    double h3 = tau*tau*tau - tau*tau;

    double dh0 = (6*tau*tau - 6*tau) / dt;
    double dh1 = (-6*tau*tau + 6*tau) / dt;
    double dh2 = (3*tau*tau - 4*tau + 1) / dt;
    double dh3 = (3*tau*tau - 2*tau) / dt;

    double ddh0 = (12*tau - 6) / (dt*dt);
    double ddh1 = (-12*tau + 6) / (dt*dt);
    double ddh2 = (6*tau - 4) / (dt*dt);
    double ddh3 = (6*tau - 2) / (dt*dt);

    for (int j = 0; j < n_joints; j++) {
        double q0 = waypoints[segment * n_joints + j];
        double q1 = waypoints[(segment + 1) * n_joints + j];
        double v0 = 0.0;
        double v1 = 0.0;

        position[j] = h0*q0 + h1*q1 + h2*v0*dt + h3*v1*dt;

        if (velocity) {
            velocity[j] = dh0*q0 + dh1*q1 + dh2*v0*dt + dh3*v1*dt;
        }

        if (acceleration) {
            acceleration[j] = ddh0*q0 + ddh1*q1 + ddh2*v0*dt + ddh3*v1*dt;
        }
    }

    return 0;
}

int hala_robotics_trajectory_spline(
    const double* waypoints,
    const double* times,
    int n_waypoints,
    int n_joints,
    double t,
    double* position,
    double* velocity,
    double* acceleration
) {
    if (!waypoints || !times || !position || n_waypoints < 2 || n_joints <= 0) {
        return -1;
    }

    int segment = -1;
    for (int i = 0; i < n_waypoints - 1; i++) {
        if (t >= times[i] && t <= times[i+1]) {
            segment = i;
            break;
        }
    }

    if (segment < 0) {
        if (t < times[0]) {
            memcpy(position, waypoints, n_joints * sizeof(double));
            if (velocity) memset(velocity, 0, n_joints * sizeof(double));
            if (acceleration) memset(acceleration, 0, n_joints * sizeof(double));
            return 0;
        } else {
            memcpy(position, &waypoints[(n_waypoints-1) * n_joints], n_joints * sizeof(double));
            if (velocity) memset(velocity, 0, n_joints * sizeof(double));
            if (acceleration) memset(acceleration, 0, n_joints * sizeof(double));
            return 0;
        }
    }

    double t0 = times[segment];
    double t1 = times[segment + 1];
    double tau = (t - t0) / (t1 - t0);

    for (int j = 0; j < n_joints; j++) {
        double q0 = waypoints[segment * n_joints + j];
        double q1 = waypoints[(segment + 1) * n_joints + j];

        position[j] = q0 + (q1 - q0) * tau;

        if (velocity) {
            velocity[j] = (q1 - q0) / (t1 - t0);
        }

        if (acceleration) {
            acceleration[j] = 0.0;
        }
    }

    return 0;
}

int hala_robotics_trajectory_trapezoidal(
    double q_start,
    double q_end,
    double v_max,
    double a_max,
    double t,
    double* position,
    double* velocity,
    double* acceleration
) {
    if (!position || v_max <= 0 || a_max <= 0) {
        return -1;
    }

    double dq = q_end - q_start;
    double sign = (dq >= 0) ? 1.0 : -1.0;
    dq = fabs(dq);

    double t_acc = v_max / a_max;
    double q_acc = 0.5 * a_max * t_acc * t_acc;

    double t_total, t_cruise;
    if (2 * q_acc <= dq) {
        double q_cruise = dq - 2 * q_acc;
        t_cruise = q_cruise / v_max;
        t_total = 2 * t_acc + t_cruise;
    } else {
        t_acc = sqrt(dq / a_max);
        t_cruise = 0;
        t_total = 2 * t_acc;
        v_max = a_max * t_acc;
    }

    if (t < 0) t = 0;
    if (t > t_total) t = t_total;

    if (t <= t_acc) {
        *position = q_start + sign * 0.5 * a_max * t * t;
        if (velocity) *velocity = sign * a_max * t;
        if (acceleration) *acceleration = sign * a_max;
    } else if (t <= t_acc + t_cruise) {
        double t1 = t - t_acc;
        *position = q_start + sign * (0.5 * a_max * t_acc * t_acc + v_max * t1);
        if (velocity) *velocity = sign * v_max;
        if (acceleration) *acceleration = 0.0;
    } else {
        double t2 = t - t_acc - t_cruise;
        *position = q_start + sign * (0.5 * a_max * t_acc * t_acc + v_max * t_cruise +
                                      v_max * t2 - 0.5 * a_max * t2 * t2);
        if (velocity) *velocity = sign * (v_max - a_max * t2);
        if (acceleration) *acceleration = -sign * a_max;
    }

    return 0;
}

}
