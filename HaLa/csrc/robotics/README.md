# HaLa Robotics and Control System Modules

## Overview

This directory contains the robotics and control system implementations for the HaLa project, following the development plans:
- `20_HaLa_Robotics_Autonomous_and_Perception_Plan.md`
- `15_HaLa_Control_System_and_Automation_Plan.md`

## Directory Structure

```
csrc/
├── robotics/
│   ├── kinematics.cpp      # Forward/inverse kinematics, Jacobian
│   ├── dynamics.cpp         # Robot dynamics (Lagrangian, Newton-Euler)
│   ├── trajectory.cpp       # Trajectory planning (polynomial, spline, trapezoidal)
│   └── collision.cpp        # Collision detection and avoidance
│
├── control/
│   ├── pid.cpp             # PID controller and state-space control
│   ├── advanced.cpp        # LQR, MPC (Model Predictive Control)
│   └── adaptive.cpp        # Adaptive control and system identification
│
└── include/
    ├── hala_robotics_core.h
    └── hala_control_core.h
```

## Robotics Module

### Kinematics
- **Forward Kinematics (DH)**: Compute end-effector pose from joint angles using Denavit-Hartenberg parameters
- **Inverse Kinematics**: Numerical solver for joint angles from target pose
- **Jacobian**: Geometric Jacobian computation for velocity mapping

### Dynamics
- **Mass Matrix**: Compute inertia matrix M(q)
- **Coriolis Matrix**: Compute Coriolis and centrifugal forces C(q,q̇)
- **Gravity Vector**: Compute gravitational torques G(q)
- **Forward Dynamics**: Compute joint accelerations from torques
- **Inverse Dynamics**: Compute required torques from desired motion

### Trajectory Planning
- **Polynomial Trajectories**: Cubic/quintic polynomial interpolation
- **Spline Trajectories**: Smooth spline-based paths
- **Trapezoidal Profiles**: Velocity-limited trapezoidal motion profiles

### Collision Detection
- **Sphere-Sphere**: Fast collision detection between spheres
- **AABB-AABB**: Axis-aligned bounding box collision
- **Ray-Sphere**: Ray casting for obstacle detection
- **Point-Segment Distance**: Closest point and distance computation

## Control System Module

### PID Control
- **PID Controller**: Proportional-Integral-Derivative control with anti-windup
- **Ziegler-Nichols Tuning**: Automatic PID parameter tuning
- **State-Space Representation**: Linear state-space models

### Advanced Control
- **LQR (Linear Quadratic Regulator)**: Optimal state feedback control
- **MPC (Model Predictive Control)**: Receding horizon optimal control
- **State-Space Control**: General linear system control

### Adaptive Control
- **Adaptive Controller**: Real-time parameter adaptation
- **System Identification**: ARX model identification from input-output data
- **Lyapunov Stability**: Stability analysis tools

## Integration

These modules integrate with:
- **ODE Solvers** (`csrc/ode/`): For dynamic simulation
- **Optimization** (`csrc/optim/`): For trajectory optimization and MPC
- **Linear Algebra** (`csrc/linalg/`): For matrix operations
- **Numerical Methods** (`csrc/numeric/`): For integration and differentiation

## Usage Example

### Robotics - Forward Kinematics
```c
hala_dh_params_t dh[3] = {
    {0.0, 0.0, 0.5, 0.0},
    {0.0, 0.0, 0.5, 0.0},
    {0.0, 0.0, 0.3, 0.0}
};
double q[3] = {0.0, M_PI/4, -M_PI/4};
double T[16];
hala_robotics_forward_kinematics_dh(dh, q, 3, T);
```

### Control - PID Controller
```c
hala_pid_controller_t pid;
hala_control_pid_init(&pid, 1.0, 0.1, 0.05, 0.01, -10.0, 10.0);

double output;
hala_control_pid_compute(&pid, 100.0, 95.0, &output);
```

### Control - LQR
```c
double A[4] = {0, 1, -1, -0.5};
double B[2] = {0, 1};
double Q[4] = {1, 0, 0, 1};
double R[1] = {0.1};
double K[2];
hala_control_lqr_solve(A, B, Q, R, 2, 1, 1000, 1e-6, K);
```

## Build

These modules are automatically included in the main HaLa build:

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## Testing

Test files will be added to `csrc/tests/`:
- `test_robotics_kinematics.cpp`
- `test_robotics_dynamics.cpp`
- `test_control_pid.cpp`
- `test_control_lqr.cpp`

## Performance

- **Language**: C++17 with C linkage for ABI stability
- **Memory**: Stack allocation preferred, minimal heap usage
- **Platform**: Windows-first, cross-platform compatible
- **Real-time**: Suitable for real-time control loops (< 1ms)

## Future Extensions

- Mobile robot models (differential drive, Ackermann)
- Parallel robot kinematics (Stewart platform, Delta robot)
- Robust control (H∞, μ-synthesis)
- Nonlinear MPC
- Path planning (RRT, A*)
- Sensor fusion and state estimation

## References

- Development Plan 15: Control System and Automation
- Development Plan 20: Robotics, Autonomous Systems and Perception
- MATLAB Robotics System Toolbox (reference for API design)
- ROS 2 (reference for workflow patterns)
