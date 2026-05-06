/******************************************************************************
 * hala_robotics.c - Comprehensive Robotics Library
 *
 * Transforms, Kinematics, Dynamics, Trajectory, Planning, Control, Sensors
 * Dependencies: math.h, stdlib.h, string.h (no external libraries)
 * Pure C11 implementation.
 *
 * Naming convention: hala_rob_*
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef HALA_PI
#define HALA_PI M_PI
#endif

#define HALA_ROB_MAX_JOINTS    12
#define HALA_ROB_MAX_DIM       6
#define HALA_ROB_MAX_WAYPOINTS 64
#define HALA_ROB_MAX_PATH      2048
#define HALA_ROB_MAX_NODES     8192
#define HALA_ROB_MAX_GRID_DIM  256
#define HALA_ROB_MAX_PARTICLES 500
#define HALA_ROB_MAX_BEAMS     360
#define HALA_ROB_MAX_TRAJ      4096
#define HALA_ROB_MAX_OBSTACLES 64

/* ============================================================
 *  UTILITY: PRNG (xorshift64)
 * ============================================================ */
static unsigned long long hala_rob_rng_state = 0xDEADBEEFCAFEBABEULL;

static void hala_rob_srand(unsigned long long seed) {
    hala_rob_rng_state = seed ? seed : 0xDEADBEEFCAFEBABEULL;
}

static unsigned long long hala_rob_xorshift64(void) {
    unsigned long long x = hala_rob_rng_state;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    hala_rob_rng_state = x;
    return x;
}

static double hala_rob_rand_uniform(void) {
    return (hala_rob_xorshift64() >> 11) * (1.0 / 9007199254740992.0);
}

static double hala_rob_rand_gauss(void) {
    double u1 = hala_rob_rand_uniform();
    double u2 = hala_rob_rand_uniform();
    if (u1 < 1e-15) u1 = 1e-15;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static double hala_rob_rand_normal(void) {
    return hala_rob_rand_gauss();
}

static double hala_rob_rand_range(double lo, double hi) {
    return lo + (hi - lo) * hala_rob_rand_uniform();
}

/* ============================================================
 *  UTILITY: Small matrix/vector operations
 * ============================================================ */
static void mat4_identity(double T[4][4]) {
    memset(T, 0, 16 * sizeof(double));
    T[0][0] = T[1][1] = T[2][2] = T[3][3] = 1.0;
}

static void mat4_copy(double dst[4][4], const double src[4][4]) {
    memcpy(dst, src, 16 * sizeof(double));
}

static void mat4_mul(double C[4][4], const double A[4][4], const double B[4][4]) {
    double tmp[4][4];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            tmp[i][j] = 0.0;
            for (int k = 0; k < 4; k++)
                tmp[i][j] += A[i][k] * B[k][j];
        }
    memcpy(C, tmp, 16 * sizeof(double));
}

static void mat3_mul(double C[3][3], const double A[3][3], const double B[3][3]) {
    double tmp[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            tmp[i][j] = 0.0;
            for (int k = 0; k < 3; k++)
                tmp[i][j] += A[i][k] * B[k][j];
        }
    memcpy(C, tmp, 9 * sizeof(double));
}

static void mat3_transpose(double At[3][3], const double A[3][3]) {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            At[i][j] = A[j][i];
}

static void mat3_vec_mul(double out[3], const double M[3][3], const double v[3]) {
    for (int i = 0; i < 3; i++) {
        out[i] = 0.0;
        for (int j = 0; j < 3; j++) out[i] += M[i][j] * v[j];
    }
}

static double vec3_dot(const double a[3], const double b[3]) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

static double vec3_norm(const double v[3]) {
    return sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
}

static void vec3_cross(double out[3], const double a[3], const double b[3]) {
    out[0] = a[1]*b[2] - a[2]*b[1];
    out[1] = a[2]*b[0] - a[0]*b[2];
    out[2] = a[0]*b[1] - a[1]*b[0];
}

static void vec3_sub(double out[3], const double a[3], const double b[3]) {
    out[0]=a[0]-b[0]; out[1]=a[1]-b[1]; out[2]=a[2]-b[2];
}

static void vec3_add(double out[3], const double a[3], const double b[3]) {
    out[0]=a[0]+b[0]; out[1]=a[1]+b[1]; out[2]=a[2]+b[2];
}

static void vec3_scale(double out[3], const double v[3], double s) {
    out[0]=v[0]*s; out[1]=v[1]*s; out[2]=v[2]*s;
}

static double vecn_dot(const double *a, const double *b, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i]*b[i];
    return s;
}

static double vecn_norm(const double *v, int n) {
    return sqrt(vecn_dot(v, v, n));
}

static double clampd(double x, double lo, double hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static void matn_mul(double *C, const double *A, const double *B, int m, int p, int n) {
    double tmp[HALA_ROB_MAX_JOINTS * HALA_ROB_MAX_JOINTS];
    for (int i = 0; i < m; i++)
        for (int j = 0; j < n; j++) {
            double s = 0.0;
            for (int k = 0; k < p; k++) s += A[i*p+k]*B[k*n+j];
            tmp[i*n+j] = s;
        }
    memcpy(C, tmp, m*n*sizeof(double));
}

static void matn_vec_mul(double *out, const double *A, const double *v, int m, int n) {
    for (int i = 0; i < m; i++) {
        double s = 0.0;
        for (int j = 0; j < n; j++) s += A[i*n+j]*v[j];
        out[i] = s;
    }
}

static void matn_transpose(double *At, const double *A, int m, int n) {
    for (int i = 0; i < m; i++)
        for (int j = 0; j < n; j++)
            At[j*m+i] = A[i*n+j];
}

static void matn_identity(double *A, int n) {
    memset(A, 0, n*n*sizeof(double));
    for (int i = 0; i < n; i++) A[i*n+i] = 1.0;
}

static int matn_solve(const double *A_in, const double *b_in, double *x, int n) {
    double A[HALA_ROB_MAX_JOINTS * HALA_ROB_MAX_JOINTS];
    double b[HALA_ROB_MAX_JOINTS];
    memcpy(A, A_in, n*n*sizeof(double));
    memcpy(b, b_in, n*sizeof(double));
    for (int col = 0; col < n; col++) {
        int max_row = col;
        double max_val = fabs(A[col*n+col]);
        for (int row = col+1; row < n; row++) {
            double v = fabs(A[row*n+col]);
            if (v > max_val) { max_val = v; max_row = row; }
        }
        if (max_val < 1e-15) return -1;
        if (max_row != col) {
            for (int j = 0; j < n; j++) {
                double tmp = A[col*n+j]; A[col*n+j] = A[max_row*n+j]; A[max_row*n+j] = tmp;
            }
            double tmp = b[col]; b[col] = b[max_row]; b[max_row] = tmp;
        }
        for (int row = col+1; row < n; row++) {
            double factor = A[row*n+col] / A[col*n+col];
            for (int j = col; j < n; j++) A[row*n+j] -= factor*A[col*n+j];
            b[row] -= factor*b[col];
        }
    }
    for (int i = n-1; i >= 0; i--) {
        double s = b[i];
        for (int j = i+1; j < n; j++) s -= A[i*n+j]*x[j];
        x[i] = s / A[i*n+i];
    }
    return 0;
}

static int matn_invert(double *Ainv, const double *A, int n) {
    double aug[HALA_ROB_MAX_JOINTS * HALA_ROB_MAX_JOINTS * 2];
    int n2 = 2*n;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            aug[i*n2+j] = A[i*n+j];
            aug[i*n2+n+j] = (i==j) ? 1.0 : 0.0;
        }
    }
    for (int col = 0; col < n; col++) {
        int max_row = col;
        double max_val = fabs(aug[col*n2+col]);
        for (int row = col+1; row < n; row++) {
            double v = fabs(aug[row*n2+col]);
            if (v > max_val) { max_val = v; max_row = row; }
        }
        if (max_val < 1e-15) return -1;
        if (max_row != col) {
            for (int j = 0; j < n2; j++) {
                double tmp = aug[col*n2+j]; aug[col*n2+j] = aug[max_row*n2+j]; aug[max_row*n2+j] = tmp;
            }
        }
        double pivot = aug[col*n2+col];
        for (int j = 0; j < n2; j++) aug[col*n2+j] /= pivot;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double factor = aug[row*n2+col];
            for (int j = 0; j < n2; j++) aug[row*n2+j] -= factor*aug[col*n2+j];
        }
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            Ainv[i*n+j] = aug[i*n2+n+j];
    return 0;
}

static void tridiag_solve(const double *lower, const double *diag,
                           const double *upper, const double *rhs,
                           double *x, int n) {
    double c[HALA_ROB_MAX_WAYPOINTS], d[HALA_ROB_MAX_WAYPOINTS];
    double bb[HALA_ROB_MAX_WAYPOINTS], a[HALA_ROB_MAX_WAYPOINTS];
    if (n > HALA_ROB_MAX_WAYPOINTS) n = HALA_ROB_MAX_WAYPOINTS;
    memcpy(c, upper, (n-1)*sizeof(double));
    memcpy(d, rhs, n*sizeof(double));
    memcpy(a, lower, (n-1)*sizeof(double));
    memcpy(bb, diag, n*sizeof(double));
    for (int i = 1; i < n; i++) {
        if (fabs(bb[i-1]) < 1e-30) continue;
        double w = a[i-1] / bb[i-1];
        bb[i] -= w*c[i-1];
        d[i] -= w*d[i-1];
    }
    memset(x, 0, n*sizeof(double));
    if (fabs(bb[n-1]) > 1e-30) x[n-1] = d[n-1]/bb[n-1];
    for (int i = n-2; i >= 0; i--)
        if (fabs(bb[i]) > 1e-30) x[i] = (d[i] - c[i]*x[i+1]) / bb[i];
}

/* ============================================================
 *  SECTION 1: TRANSFORMS (hala_rob_*)
 * ============================================================ */

/* --- Skew-symmetric matrix from 3-vector --- */
void hala_rob_skew(double K[3][3], const double v[3]) {
    K[0][0] =  0.0;  K[0][1] = -v[2]; K[0][2] =  v[1];
    K[1][0] =  v[2]; K[1][1] =  0.0;  K[1][2] = -v[0];
    K[2][0] = -v[1]; K[2][1] =  v[0]; K[2][2] =  0.0;
}

/* --- Elementary rotation matrices --- */
void hala_rob_rotx(double R[3][3], double angle) {
    double c = cos(angle), s = sin(angle);
    R[0][0]=1; R[0][1]=0;  R[0][2]=0;
    R[1][0]=0; R[1][1]=c;  R[1][2]=-s;
    R[2][0]=0; R[2][1]=s;  R[2][2]=c;
}

void hala_rob_roty(double R[3][3], double angle) {
    double c = cos(angle), s = sin(angle);
    R[0][0]=c;  R[0][1]=0; R[0][2]=s;
    R[1][0]=0;  R[1][1]=1; R[1][2]=0;
    R[2][0]=-s; R[2][1]=0; R[2][2]=c;
}

void hala_rob_rotz(double R[3][3], double angle) {
    double c = cos(angle), s = sin(angle);
    R[0][0]=c;  R[0][1]=-s; R[0][2]=0;
    R[1][0]=s;  R[1][1]=c;  R[1][2]=0;
    R[2][0]=0;  R[2][1]=0;  R[2][2]=1;
}

void hala_rob_rot2d(double R[2][2], double angle) {
    double c = cos(angle), s = sin(angle);
    R[0][0]=c; R[0][1]=-s;
    R[1][0]=s; R[1][1]=c;
}

/* --- Euler angles to rotation matrix (intrinsic xyz or zyx) --- */
void hala_rob_euler2rot(double R[3][3], double roll, double pitch, double yaw,
                        const char *convention) {
    double R1[3][3], R2[3][3], R3[3][3], tmp[3][3];
    if (convention[0]=='x') hala_rob_rotx(R1, roll);
    else if (convention[0]=='y') hala_rob_roty(R1, roll);
    else hala_rob_rotz(R1, roll);

    if (convention[1]=='x') hala_rob_rotx(R2, pitch);
    else if (convention[1]=='y') hala_rob_roty(R2, pitch);
    else hala_rob_rotz(R2, pitch);

    if (convention[2]=='x') hala_rob_rotx(R3, yaw);
    else if (convention[2]=='y') hala_rob_roty(R3, yaw);
    else hala_rob_rotz(R3, yaw);

    mat3_mul(tmp, R1, R2);
    mat3_mul(R, tmp, R3);
}

/* --- Rotation matrix to Euler angles (xyz or zyx) --- */
void hala_rob_rot2euler(const double R[3][3], double *roll, double *pitch, double *yaw,
                        const char *convention) {
    if (convention[0]=='x' && convention[1]=='y' && convention[2]=='z') {
        double cy = sqrt(R[0][0]*R[0][0] + R[1][0]*R[1][0]);
        if (cy > 1e-6) {
            *roll  = atan2(R[2][1], R[2][2]);
            *pitch = atan2(-R[2][0], cy);
            *yaw   = atan2(R[1][0], R[0][0]);
        } else {
            *roll  = 0.0;
            *pitch = atan2(-R[2][0], cy);
            *yaw   = atan2(-R[0][1], R[1][1]);
        }
    } else { /* zyx */
        double cp = sqrt(R[0][0]*R[0][0] + R[0][1]*R[0][1]);
        if (cp > 1e-6) {
            *roll  = atan2(-R[1][2], R[2][2]);
            *pitch = atan2(R[0][2], cp);
            *yaw   = atan2(-R[0][1], R[0][0]);
        } else {
            *roll  = 0.0;
            *pitch = atan2(R[0][2], cp);
            *yaw   = atan2(R[1][0], R[1][1]);
        }
    }
}

/* --- Quaternion [w,x,y,z] to rotation matrix --- */
void hala_rob_quat2rot(double R[3][3], const double q[4]) {
    double n = sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);
    double w=q[0]/n, x=q[1]/n, y=q[2]/n, z=q[3]/n;
    R[0][0]=1-2*(y*y+z*z); R[0][1]=2*(x*y-w*z);   R[0][2]=2*(x*z+w*y);
    R[1][0]=2*(x*y+w*z);   R[1][1]=1-2*(x*x+z*z); R[1][2]=2*(y*z-w*x);
    R[2][0]=2*(x*z-w*y);   R[2][1]=2*(y*z+w*x);   R[2][2]=1-2*(x*x+y*y);
}

/* --- Rotation matrix to quaternion [w,x,y,z] (Shepperd's method) --- */
void hala_rob_rot2quat(double q[4], const double R[3][3]) {
    double tr = R[0][0]+R[1][1]+R[2][2];
    if (tr > 0) {
        double s = 2.0*sqrt(tr+1.0);
        q[0]=0.25*s; q[1]=(R[2][1]-R[1][2])/s;
        q[2]=(R[0][2]-R[2][0])/s; q[3]=(R[1][0]-R[0][1])/s;
    } else if (R[0][0]>R[1][1] && R[0][0]>R[2][2]) {
        double s = 2.0*sqrt(1.0+R[0][0]-R[1][1]-R[2][2]);
        q[0]=(R[2][1]-R[1][2])/s; q[1]=0.25*s;
        q[2]=(R[0][1]+R[1][0])/s; q[3]=(R[0][2]+R[2][0])/s;
    } else if (R[1][1]>R[2][2]) {
        double s = 2.0*sqrt(1.0+R[1][1]-R[0][0]-R[2][2]);
        q[0]=(R[0][2]-R[2][0])/s; q[1]=(R[0][1]+R[1][0])/s;
        q[2]=0.25*s; q[3]=(R[1][2]+R[2][1])/s;
    } else {
        double s = 2.0*sqrt(1.0+R[2][2]-R[0][0]-R[1][1]);
        q[0]=(R[1][0]-R[0][1])/s; q[1]=(R[0][2]+R[2][0])/s;
        q[2]=(R[1][2]+R[2][1])/s; q[3]=0.25*s;
    }
    if (q[0] < 0) { q[0]=-q[0]; q[1]=-q[1]; q[2]=-q[2]; q[3]=-q[3]; }
}

/* --- Quaternion algebra --- */
void hala_rob_quat_multiply(double out[4], const double q1[4], const double q2[4]) {
    out[0] = q1[0]*q2[0]-q1[1]*q2[1]-q1[2]*q2[2]-q1[3]*q2[3];
    out[1] = q1[0]*q2[1]+q1[1]*q2[0]+q1[2]*q2[3]-q1[3]*q2[2];
    out[2] = q1[0]*q2[2]-q1[1]*q2[3]+q1[2]*q2[0]+q1[3]*q2[1];
    out[3] = q1[0]*q2[3]+q1[1]*q2[2]-q1[2]*q2[1]+q1[3]*q2[0];
}

void hala_rob_quat_conjugate(double out[4], const double q[4]) {
    out[0]=q[0]; out[1]=-q[1]; out[2]=-q[2]; out[3]=-q[3];
}

void hala_rob_quat_inverse(double out[4], const double q[4]) {
    double n2 = q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3];
    if (n2 < 1e-15) n2 = 1e-15;
    out[0]=q[0]/n2; out[1]=-q[1]/n2; out[2]=-q[2]/n2; out[3]=-q[3]/n2;
}

void hala_rob_quat_slerp(double out[4], const double q1[4], const double q2_in[4], double t) {
    double a[4], b[4];
    double n1 = sqrt(q1[0]*q1[0]+q1[1]*q1[1]+q1[2]*q1[2]+q1[3]*q1[3]);
    double n2 = sqrt(q2_in[0]*q2_in[0]+q2_in[1]*q2_in[1]+q2_in[2]*q2_in[2]+q2_in[3]*q2_in[3]);
    for (int i=0;i<4;i++) { a[i]=q1[i]/n1; b[i]=q2_in[i]/n2; }
    double dot = a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];
    if (dot < 0.0) { for (int i=0;i<4;i++) b[i]=-b[i]; dot=-dot; }
    dot = clampd(dot, -1.0, 1.0);
    if (dot > 0.9995) {
        for (int i=0;i<4;i++) out[i] = a[i]+t*(b[i]-a[i]);
        double n = sqrt(out[0]*out[0]+out[1]*out[1]+out[2]*out[2]+out[3]*out[3]);
        for (int i=0;i<4;i++) out[i]/=n;
        return;
    }
    double theta = acos(dot);
    double st = sin(theta);
    double s1 = sin((1.0-t)*theta)/st;
    double s2 = sin(t*theta)/st;
    for (int i=0;i<4;i++) out[i] = s1*a[i]+s2*b[i];
}

/* --- Axis-angle to rotation matrix (Rodrigues) --- */
void hala_rob_axis_angle2rot(double R[3][3], const double axis[3], double angle) {
    double ax[3], n = vec3_norm(axis);
    if (n < 1e-15) { n = 1.0; ax[0]=0; ax[1]=0; ax[2]=1; }
    else { ax[0]=axis[0]/n; ax[1]=axis[1]/n; ax[2]=axis[2]/n; }
    double K[3][3], K2[3][3];
    hala_rob_skew(K, ax);
    mat3_mul(K2, K, K);
    double sa = sin(angle), ca = cos(angle);
    for (int i=0;i<3;i++)
        for (int j=0;j<3;j++)
            R[i][j] = (i==j?1.0:0.0) + sa*K[i][j] + (1.0-ca)*K2[i][j];
}

/* --- Rotation matrix to axis-angle --- */
void hala_rob_rot2axis_angle(double axis[3], double *angle, const double R[3][3]) {
    double tr = R[0][0]+R[1][1]+R[2][2];
    *angle = acos(clampd((tr-1.0)/2.0, -1.0, 1.0));
    if (fabs(*angle) < 1e-8) {
        axis[0]=0; axis[1]=0; axis[2]=1; *angle=0;
        return;
    }
    if (fabs(*angle - M_PI) < 1e-6) {
        double B[3][3];
        for (int i=0;i<3;i++) for (int j=0;j<3;j++) B[i][j]=R[i][j]+(i==j?1.0:0.0);
        int idx=0; double mx=0;
        for (int j=0;j<3;j++) {
            double cn=sqrt(B[0][j]*B[0][j]+B[1][j]*B[1][j]+B[2][j]*B[2][j]);
            if (cn>mx) { mx=cn; idx=j; }
        }
        double nn = sqrt(B[0][idx]*B[0][idx]+B[1][idx]*B[1][idx]+B[2][idx]*B[2][idx]);
        axis[0]=B[0][idx]/nn; axis[1]=B[1][idx]/nn; axis[2]=B[2][idx]/nn;
        return;
    }
    double sa2 = 2.0*sin(*angle);
    axis[0]=(R[2][1]-R[1][2])/sa2;
    axis[1]=(R[0][2]-R[2][0])/sa2;
    axis[2]=(R[1][0]-R[0][1])/sa2;
}

/* --- Homogeneous transform from R and t --- */
void hala_rob_homogeneous(double T[4][4], const double R[3][3], const double t[3]) {
    mat4_identity(T);
    for (int i=0;i<3;i++) { for (int j=0;j<3;j++) T[i][j]=R[i][j]; T[i][3]=t[i]; }
}

/* --- Invert homogeneous transform --- */
void hala_rob_inv_homogeneous(double Tinv[4][4], const double T[4][4]) {
    mat4_identity(Tinv);
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) Tinv[i][j]=T[j][i]; /* R^T */
    for (int i=0;i<3;i++) {
        Tinv[i][3] = 0;
        for (int j=0;j<3;j++) Tinv[i][3] -= Tinv[i][j]*T[j][3]; /* -R^T * t */
    }
}

/* --- 6x6 Adjoint of homogeneous transform --- */
void hala_rob_adjoint(double Ad[6][6], const double T[4][4]) {
    double pK[3][3], pKR[3][3];
    double p[3] = {T[0][3], T[1][3], T[2][3]};
    double R[3][3];
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) R[i][j]=T[i][j];
    hala_rob_skew(pK, p);
    mat3_mul(pKR, pK, R);
    memset(Ad, 0, 36*sizeof(double));
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) {
        Ad[i][j] = R[i][j];
        Ad[i+3][j+3] = R[i][j];
        Ad[i+3][j] = pKR[i][j];
    }
}

/* --- Twist exponential map to homogeneous transform --- */
void hala_rob_twist2transform(double T[4][4], const double twist[6], double theta) {
    double omega[3]={twist[0],twist[1],twist[2]};
    double v[3]={twist[3],twist[4],twist[5]};
    double omega_norm = vec3_norm(omega);
    mat4_identity(T);
    if (omega_norm < 1e-10) {
        T[0][3]=v[0]*theta; T[1][3]=v[1]*theta; T[2][3]=v[2]*theta;
        return;
    }
    double oh[3], vh[3];
    for (int i=0;i<3;i++) { oh[i]=omega[i]/omega_norm; vh[i]=v[i]/omega_norm; }
    double th = theta*omega_norm;
    double K[3][3], K2[3][3];
    hala_rob_skew(K, oh);
    mat3_mul(K2, K, K);
    double sa=sin(th), ca=cos(th);
    double R[3][3], G[3][3];
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) {
        R[i][j] = (i==j?1.0:0.0) + sa*K[i][j] + (1.0-ca)*K2[i][j];
        G[i][j] = (i==j?1.0:0.0)*th + (1.0-ca)*K[i][j] + (th-sa)*K2[i][j];
    }
    double p[3];
    mat3_vec_mul(p, G, vh);
    for (int i=0;i<3;i++) { for (int j=0;j<3;j++) T[i][j]=R[i][j]; T[i][3]=p[i]; }
}

/* --- Standard DH transform --- */
void hala_rob_dh_transform(double T[4][4], double theta, double d, double a, double alpha) {
    double ct=cos(theta), st=sin(theta);
    double ca=cos(alpha), sa=sin(alpha);
    T[0][0]=ct; T[0][1]=-st*ca; T[0][2]=st*sa;  T[0][3]=a*ct;
    T[1][0]=st; T[1][1]=ct*ca;  T[1][2]=-ct*sa; T[1][3]=a*st;
    T[2][0]=0;  T[2][1]=sa;     T[2][2]=ca;      T[2][3]=d;
    T[3][0]=0;  T[3][1]=0;      T[3][2]=0;       T[3][3]=1;
}

/* --- Modified DH transform --- */
void hala_rob_mdh_transform(double T[4][4], double theta, double d,
                             double a, double alpha) {
    double ca=cos(alpha), sa=sin(alpha);
    double ct=cos(theta), st=sin(theta);
    T[0][0]=ct;     T[0][1]=-st;    T[0][2]=0;   T[0][3]=a;
    T[1][0]=st*ca;  T[1][1]=ct*ca;  T[1][2]=-sa; T[1][3]=-sa*d;
    T[2][0]=st*sa;  T[2][1]=ct*sa;  T[2][2]=ca;  T[2][3]=ca*d;
    T[3][0]=0;      T[3][1]=0;      T[3][2]=0;   T[3][3]=1;
}

/* ============================================================
 *  SECTION 2: KINEMATICS (hala_rob_*)
 * ============================================================ */

/* --- Forward kinematics for a serial chain using DH parameters ---
 * dh_params: n_joints x 4 array [theta_offset, d, a, alpha]
 * q: joint angles (added to theta_offset for revolute joints)
 * joint_types: 0=revolute, 1=prismatic
 * T_out: resulting 4x4 homogeneous transform
 * T_all: optional (n_joints+1) x 4x4 array of all intermediate transforms
 */
void hala_rob_fk_dh(double T_out[4][4], const double *dh_params,
                     const double *q, const int *joint_types, int n_joints,
                     double (*T_all)[4][4]) {
    double T_acc[4][4], Ti[4][4];
    mat4_identity(T_acc);
    if (T_all) mat4_copy(T_all[0], T_acc);
    for (int i = 0; i < n_joints; i++) {
        double theta_off = dh_params[i*4+0];
        double d_val     = dh_params[i*4+1];
        double a_val     = dh_params[i*4+2];
        double alpha_val = dh_params[i*4+3];
        double theta, d;
        if (joint_types[i] == 0) { /* revolute */
            theta = theta_off + q[i];
            d = d_val;
        } else { /* prismatic */
            theta = theta_off;
            d = d_val + q[i];
        }
        hala_rob_dh_transform(Ti, theta, d, a_val, alpha_val);
        double tmp[4][4];
        mat4_mul(tmp, T_acc, Ti);
        mat4_copy(T_acc, tmp);
        if (T_all) mat4_copy(T_all[i+1], T_acc);
    }
    mat4_copy(T_out, T_acc);
}

/* --- Geometric Jacobian (6 x n_joints) ---
 * J_out: flat 6*n_joints array, column-major per joint
 * T_all: (n_joints+1) x 4x4 intermediate transforms from FK
 */
void hala_rob_jacobian(double *J_out, const double (*T_all)[4][4],
                        const int *joint_types, int n_joints) {
    double pe[3] = {T_all[n_joints][0][3], T_all[n_joints][1][3], T_all[n_joints][2][3]};
    for (int i = 0; i < n_joints; i++) {
        double zi[3] = {T_all[i][0][2], T_all[i][1][2], T_all[i][2][2]};
        double pi[3] = {T_all[i][0][3], T_all[i][1][3], T_all[i][2][3]};
        if (joint_types[i] == 0) { /* revolute */
            double dp[3];
            vec3_sub(dp, pe, pi);
            double cross[3];
            vec3_cross(cross, zi, dp);
            /* Linear velocity part (rows 0-2) */
            J_out[0*n_joints+i] = cross[0];
            J_out[1*n_joints+i] = cross[1];
            J_out[2*n_joints+i] = cross[2];
            /* Angular velocity part (rows 3-5) */
            J_out[3*n_joints+i] = zi[0];
            J_out[4*n_joints+i] = zi[1];
            J_out[5*n_joints+i] = zi[2];
        } else { /* prismatic */
            J_out[0*n_joints+i] = zi[0];
            J_out[1*n_joints+i] = zi[1];
            J_out[2*n_joints+i] = zi[2];
            J_out[3*n_joints+i] = 0.0;
            J_out[4*n_joints+i] = 0.0;
            J_out[5*n_joints+i] = 0.0;
        }
    }
}

/* --- Numerical Jacobian via finite differences --- */
void hala_rob_jacobian_numerical(double *J_out, const double *dh_params,
                                  const double *q, const int *joint_types,
                                  int n_joints, double eps) {
    double T_plus[4][4], T_minus[4][4];
    double q_pert[HALA_ROB_MAX_JOINTS];
    for (int j = 0; j < n_joints; j++) {
        memcpy(q_pert, q, n_joints*sizeof(double));
        q_pert[j] = q[j] + eps;
        hala_rob_fk_dh(T_plus, dh_params, q_pert, joint_types, n_joints, NULL);
        q_pert[j] = q[j] - eps;
        hala_rob_fk_dh(T_minus, dh_params, q_pert, joint_types, n_joints, NULL);
        /* Position columns */
        for (int r = 0; r < 3; r++)
            J_out[r*n_joints+j] = (T_plus[r][3] - T_minus[r][3]) / (2.0*eps);
        /* Orientation: approximate angular velocity from rotation difference */
        double Rp[3][3], Rm[3][3], RmT[3][3], dR[3][3];
        for (int a=0;a<3;a++) for (int b=0;b<3;b++) {
            Rp[a][b]=T_plus[a][b]; Rm[a][b]=T_minus[a][b];
        }
        mat3_transpose(RmT, Rm);
        mat3_mul(dR, Rp, RmT);
        /* Extract angular velocity from (dR - I) / (2*eps) using skew-symmetric part */
        J_out[3*n_joints+j] = (dR[2][1]-dR[1][2]) / (2.0*2.0*eps);
        J_out[4*n_joints+j] = (dR[0][2]-dR[2][0]) / (2.0*2.0*eps);
        J_out[5*n_joints+j] = (dR[1][0]-dR[0][1]) / (2.0*2.0*eps);
    }
}

/* --- Damped Least Squares (Levenberg-Marquardt) IK ---
 * Solves for q such that FK(q) reaches target position p_target.
 * Returns 0 on success, -1 on failure.
 */
int hala_rob_ik_damped_ls(double *q_out, const double *dh_params,
                           const double *q_init, const int *joint_types,
                           int n_joints, const double p_target[3],
                           double damping, double tol, int max_iter) {
    double q[HALA_ROB_MAX_JOINTS];
    memcpy(q, q_init, n_joints*sizeof(double));
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double J[6*HALA_ROB_MAX_JOINTS];
    double T_ee[4][4];

    for (int iter = 0; iter < max_iter; iter++) {
        hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n_joints, T_all);
        double pe[3] = {T_ee[0][3], T_ee[1][3], T_ee[2][3]};
        double err[3];
        vec3_sub(err, p_target, pe);
        double enorm = vec3_norm(err);
        if (enorm < tol) { memcpy(q_out, q, n_joints*sizeof(double)); return 0; }

        hala_rob_jacobian(J, T_all, joint_types, n_joints);
        /* Use only position rows (3 x n) */
        /* J^T * (J * J^T + lambda^2 * I)^{-1} * err */
        double JJT[3][3];
        memset(JJT, 0, sizeof(JJT));
        for (int r=0;r<3;r++) for (int c=0;c<3;c++)
            for (int k=0;k<n_joints;k++)
                JJT[r][c] += J[r*n_joints+k]*J[c*n_joints+k];
        for (int i=0;i<3;i++) JJT[i][i] += damping*damping;
        /* Solve JJT * y = err */
        double y[3];
        double A[9]; for (int i=0;i<3;i++) for (int j=0;j<3;j++) A[i*3+j]=JJT[i][j];
        matn_solve(A, err, y, 3);
        /* dq = J^T * y */
        for (int j=0;j<n_joints;j++) {
            double dq = 0;
            for (int r=0;r<3;r++) dq += J[r*n_joints+j]*y[r];
            q[j] += dq;
        }
    }
    memcpy(q_out, q, n_joints*sizeof(double));
    return -1;
}

/* --- Jacobian Transpose IK --- */
int hala_rob_ik_jacobian_transpose(double *q_out, const double *dh_params,
                                    const double *q_init, const int *joint_types,
                                    int n_joints, const double p_target[3],
                                    double alpha, double tol, int max_iter) {
    double q[HALA_ROB_MAX_JOINTS];
    memcpy(q, q_init, n_joints*sizeof(double));
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double J[6*HALA_ROB_MAX_JOINTS];
    double T_ee[4][4];

    for (int iter = 0; iter < max_iter; iter++) {
        hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n_joints, T_all);
        double pe[3] = {T_ee[0][3], T_ee[1][3], T_ee[2][3]};
        double err[3];
        vec3_sub(err, p_target, pe);
        if (vec3_norm(err) < tol) { memcpy(q_out, q, n_joints*sizeof(double)); return 0; }

        hala_rob_jacobian(J, T_all, joint_types, n_joints);
        /* dq = alpha * J_pos^T * err */
        for (int j=0;j<n_joints;j++) {
            double dq = 0;
            for (int r=0;r<3;r++) dq += J[r*n_joints+j]*err[r];
            q[j] += alpha*dq;
        }
    }
    memcpy(q_out, q, n_joints*sizeof(double));
    return -1;
}

/* --- Jacobian Pseudoinverse IK --- */
int hala_rob_ik_pseudoinverse(double *q_out, const double *dh_params,
                               const double *q_init, const int *joint_types,
                               int n_joints, const double p_target[3],
                               double tol, int max_iter) {
    double q[HALA_ROB_MAX_JOINTS];
    memcpy(q, q_init, n_joints*sizeof(double));
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double J[6*HALA_ROB_MAX_JOINTS];
    double T_ee[4][4];

    for (int iter = 0; iter < max_iter; iter++) {
        hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n_joints, T_all);
        double pe[3] = {T_ee[0][3], T_ee[1][3], T_ee[2][3]};
        double err[3];
        vec3_sub(err, p_target, pe);
        if (vec3_norm(err) < tol) { memcpy(q_out, q, n_joints*sizeof(double)); return 0; }

        hala_rob_jacobian(J, T_all, joint_types, n_joints);
        /* Jp = J_pos (3 x n), compute pinv = Jp^T * (Jp * Jp^T)^{-1} */
        double JJT[9];
        memset(JJT, 0, sizeof(JJT));
        for (int r=0;r<3;r++) for (int c=0;c<3;c++)
            for (int k=0;k<n_joints;k++)
                JJT[r*3+c] += J[r*n_joints+k]*J[c*n_joints+k];
        for (int i=0;i<3;i++) JJT[i*3+i] += 1e-10; /* regularize */
        double JJTinv[9];
        matn_invert(JJTinv, JJT, 3);
        /* dq = J^T * JJTinv * err */
        double y[3];
        matn_vec_mul(y, JJTinv, err, 3, 3);
        for (int j=0;j<n_joints;j++) {
            double dq = 0;
            for (int r=0;r<3;r++) dq += J[r*n_joints+j]*y[r];
            q[j] += dq;
        }
    }
    memcpy(q_out, q, n_joints*sizeof(double));
    return -1;
}

/* --- CCD (Cyclic Coordinate Descent) IK --- */
int hala_rob_ik_ccd(double *q_out, const double *dh_params,
                     const double *q_init, const int *joint_types,
                     int n_joints, const double p_target[3],
                     double tol, int max_iter) {
    double q[HALA_ROB_MAX_JOINTS];
    memcpy(q, q_init, n_joints*sizeof(double));
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double T_ee[4][4];

    for (int iter = 0; iter < max_iter; iter++) {
        hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n_joints, T_all);
        double pe[3] = {T_ee[0][3], T_ee[1][3], T_ee[2][3]};
        double err[3]; vec3_sub(err, p_target, pe);
        if (vec3_norm(err) < tol) { memcpy(q_out, q, n_joints*sizeof(double)); return 0; }

        /* Iterate joints from end to base */
        for (int j = n_joints-1; j >= 0; j--) {
            if (joint_types[j] != 0) continue; /* CCD for revolute only */
            hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n_joints, T_all);
            double pj[3] = {T_all[j][0][3], T_all[j][1][3], T_all[j][2][3]};
            double zj[3] = {T_all[j][0][2], T_all[j][1][2], T_all[j][2][2]};
            pe[0]=T_ee[0][3]; pe[1]=T_ee[1][3]; pe[2]=T_ee[2][3];
            /* Vectors from joint to ee and target */
            double v_ee[3], v_tgt[3];
            vec3_sub(v_ee, pe, pj);
            vec3_sub(v_tgt, p_target, pj);
            /* Project onto plane perpendicular to joint axis */
            double ee_proj[3], tgt_proj[3];
            double d1 = vec3_dot(v_ee, zj);
            double d2 = vec3_dot(v_tgt, zj);
            for (int k=0;k<3;k++) { ee_proj[k]=v_ee[k]-d1*zj[k]; tgt_proj[k]=v_tgt[k]-d2*zj[k]; }
            double n1 = vec3_norm(ee_proj), n2 = vec3_norm(tgt_proj);
            if (n1 < 1e-10 || n2 < 1e-10) continue;
            for (int k=0;k<3;k++) { ee_proj[k]/=n1; tgt_proj[k]/=n2; }
            double dot = clampd(vec3_dot(ee_proj, tgt_proj), -1.0, 1.0);
            double angle = acos(dot);
            double cross[3]; vec3_cross(cross, ee_proj, tgt_proj);
            if (vec3_dot(cross, zj) < 0) angle = -angle;
            q[j] += angle;
        }
    }
    memcpy(q_out, q, n_joints*sizeof(double));
    return -1;
}

/* --- Manipulability index: sqrt(det(J * J^T)) --- */
double hala_rob_manipulability(const double *J, int n_joints) {
    /* J is 6 x n_joints, row-major with stride n_joints */
    /* Compute JJT (6x6) */
    double JJT[36];
    memset(JJT, 0, sizeof(JJT));
    for (int r=0;r<6;r++) for (int c=0;c<6;c++)
        for (int k=0;k<n_joints;k++)
            JJT[r*6+c] += J[r*n_joints+k]*J[c*n_joints+k];
    /* Compute determinant of 6x6 via LU */
    double A[36]; memcpy(A, JJT, sizeof(A));
    double det = 1.0;
    for (int col=0;col<6;col++) {
        int mx=col; double mv=fabs(A[col*6+col]);
        for (int r=col+1;r<6;r++) { double v=fabs(A[r*6+col]); if(v>mv){mv=v;mx=r;} }
        if (mv < 1e-15) return 0.0;
        if (mx!=col) {
            for (int j=0;j<6;j++) { double t=A[col*6+j]; A[col*6+j]=A[mx*6+j]; A[mx*6+j]=t; }
            det = -det;
        }
        det *= A[col*6+col];
        for (int r=col+1;r<6;r++) {
            double f=A[r*6+col]/A[col*6+col];
            for (int j=col;j<6;j++) A[r*6+j]-=f*A[col*6+j];
        }
    }
    return sqrt(fabs(det));
}

/* --- Condition number of Jacobian (ratio of max/min singular values, approx) --- */
double hala_rob_condition_number(const double *J, int n_joints) {
    /* Approximate via power iteration on J^T*J */
    double JTJ[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    memset(JTJ, 0, sizeof(JTJ));
    for (int i=0;i<n_joints;i++) for (int j=0;j<n_joints;j++)
        for (int k=0;k<6;k++)
            JTJ[i*n_joints+j] += J[k*n_joints+i]*J[k*n_joints+j];
    /* Power iteration for largest eigenvalue */
    double v[HALA_ROB_MAX_JOINTS];
    for (int i=0;i<n_joints;i++) v[i]=1.0/sqrt((double)n_joints);
    double sigma_max = 0;
    for (int it=0;it<50;it++) {
        double w[HALA_ROB_MAX_JOINTS];
        matn_vec_mul(w, JTJ, v, n_joints, n_joints);
        double nw = vecn_norm(w, n_joints);
        if (nw < 1e-15) break;
        sigma_max = nw;
        for (int i=0;i<n_joints;i++) v[i]=w[i]/nw;
    }
    /* Inverse power iteration for smallest eigenvalue */
    double JTJ_reg[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    memcpy(JTJ_reg, JTJ, n_joints*n_joints*sizeof(double));
    for (int i=0;i<n_joints;i++) JTJ_reg[i*n_joints+i] += 1e-12;
    for (int i=0;i<n_joints;i++) v[i]=1.0/sqrt((double)n_joints);
    double sigma_min = sigma_max;
    for (int it=0;it<50;it++) {
        double w[HALA_ROB_MAX_JOINTS];
        matn_solve(JTJ_reg, v, w, n_joints);
        double nw = vecn_norm(w, n_joints);
        if (nw < 1e-15) break;
        sigma_min = 1.0/nw;
        for (int i=0;i<n_joints;i++) v[i]=w[i]/nw;
    }
    if (sigma_min < 1e-15) return 1e15;
    return sqrt(sigma_max/sigma_min);
}

/* ============================================================
 *  SECTION 3: DYNAMICS (hala_rob_*)
 * ============================================================ */

/* Link parameters structure */
typedef struct {
    double mass;
    double com[3];       /* center of mass in link frame */
    double inertia[3][3]; /* 3x3 inertia tensor about COM in link frame */
} hala_rob_link_t;

/* --- Recursive Newton-Euler inverse dynamics ---
 * Computes joint torques given q, qd, qdd.
 * dh_params: n x 4 [theta_off, d, a, alpha]
 * gravity: 3-vector (e.g., {0, 0, -9.81})
 * tau_out: n-vector of joint torques
 */
void hala_rob_rnea(double *tau_out, const double *dh_params,
                    const double *q, const double *qd, const double *qdd,
                    const int *joint_types, const hala_rob_link_t *links,
                    int n, const double gravity[3]) {
    /* Forward pass: compute angular velocities, accelerations, linear accelerations */
    double omega[HALA_ROB_MAX_JOINTS+1][3];
    double alpha_a[HALA_ROB_MAX_JOINTS+1][3]; /* angular acceleration */
    double a_c[HALA_ROB_MAX_JOINTS+1][3];     /* linear acceleration of origin */
    double a_e[HALA_ROB_MAX_JOINTS+1][3];     /* linear acceleration of COM */
    double R_i[HALA_ROB_MAX_JOINTS][3][3];    /* rotation from frame i to i-1 */
    double p_i[HALA_ROB_MAX_JOINTS][3];       /* origin of frame i in frame i-1 */

    memset(omega[0], 0, 3*sizeof(double));
    memset(alpha_a[0], 0, 3*sizeof(double));
    /* Base acceleration = -gravity (to account for gravity) */
    a_c[0][0] = -gravity[0]; a_c[0][1] = -gravity[1]; a_c[0][2] = -gravity[2];

    /* Compute transforms */
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double T_ee[4][4];
    hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n, T_all);

    for (int i = 0; i < n; i++) {
        /* Extract R and p from T_all[i] to T_all[i+1] */
        double Ti_inv[4][4], Ti_rel[4][4];
        hala_rob_inv_homogeneous(Ti_inv, T_all[i]);
        mat4_mul(Ti_rel, Ti_inv, T_all[i+1]);
        for (int a=0;a<3;a++) {
            p_i[i][a] = Ti_rel[a][3];
            for (int b=0;b<3;b++) R_i[i][a][b] = Ti_rel[a][b];
        }

        double Rt[3][3];
        mat3_transpose(Rt, R_i[i]);

        if (joint_types[i] == 0) { /* revolute */
            double z0[3] = {0,0,1};
            /* omega_{i+1} = R^T * omega_i + qd_i * z0 */
            double Rw[3]; mat3_vec_mul(Rw, Rt, omega[i]);
            for (int k=0;k<3;k++) omega[i+1][k] = Rw[k] + qd[i]*z0[k];
            /* alpha_{i+1} = R^T * alpha_i + R^T * omega_i x (qd_i * z0) + qdd_i * z0 */
            double Ra[3]; mat3_vec_mul(Ra, Rt, alpha_a[i]);
            double qd_z[3] = {0, 0, qd[i]};
            double cross1[3]; vec3_cross(cross1, Rw, qd_z);
            for (int k=0;k<3;k++) alpha_a[i+1][k] = Ra[k] + cross1[k] + qdd[i]*z0[k];
        } else { /* prismatic */
            double Rw[3]; mat3_vec_mul(Rw, Rt, omega[i]);
            for (int k=0;k<3;k++) omega[i+1][k] = Rw[k];
            double Ra[3]; mat3_vec_mul(Ra, Rt, alpha_a[i]);
            for (int k=0;k<3;k++) alpha_a[i+1][k] = Ra[k];
        }

        /* Linear acceleration of frame origin */
        double cross_alpha[3], cross_omega[3], cross2[3];
        vec3_cross(cross_alpha, alpha_a[i+1], p_i[i]);
        vec3_cross(cross_omega, omega[i+1], p_i[i]);
        vec3_cross(cross2, omega[i+1], cross_omega);
        double Ra_c[3]; mat3_vec_mul(Ra_c, Rt, a_c[i]);
        if (joint_types[i] == 1) {
            double z0[3] = {0,0,1};
            double qd_z[3]; vec3_scale(qd_z, z0, qd[i]);
            double cross_qd[3]; vec3_cross(cross_qd, omega[i+1], qd_z);
            for (int k=0;k<3;k++)
                a_c[i+1][k] = Ra_c[k] + cross_alpha[k] + cross2[k] + 2.0*cross_qd[k] + qdd[i]*z0[k];
        } else {
            for (int k=0;k<3;k++)
                a_c[i+1][k] = Ra_c[k] + cross_alpha[k] + cross2[k];
        }

        /* Acceleration of COM */
        double cross_a_com[3], cross_o_com[3], cross2_com[3];
        vec3_cross(cross_a_com, alpha_a[i+1], links[i].com);
        vec3_cross(cross_o_com, omega[i+1], links[i].com);
        vec3_cross(cross2_com, omega[i+1], cross_o_com);
        for (int k=0;k<3;k++)
            a_e[i+1][k] = a_c[i+1][k] + cross_a_com[k] + cross2_com[k];
    }

    /* Backward pass: compute forces and torques */
    double f[HALA_ROB_MAX_JOINTS+2][3];
    double nn[HALA_ROB_MAX_JOINTS+2][3]; /* torques */
    memset(f[n+1], 0, 3*sizeof(double));
    memset(nn[n+1], 0, 3*sizeof(double));

    for (int i = n; i >= 1; i--) {
        double m = links[i-1].mass;
        /* f_i = R_{i+1} * f_{i+1} + m * a_e_i */
        double Rf[3];
        if (i < n) {
            mat3_vec_mul(Rf, R_i[i], f[i+1]);
        } else {
            Rf[0]=Rf[1]=Rf[2]=0;
        }
        for (int k=0;k<3;k++) f[i][k] = Rf[k] + m*a_e[i][k];

        /* n_i = I_i * alpha_i + omega_i x (I_i * omega_i) + ... */
        double Iw[3], wIw[3];
        mat3_vec_mul(Iw, links[i-1].inertia, omega[i]);
        vec3_cross(wIw, omega[i], Iw);
        double Ia[3];
        mat3_vec_mul(Ia, links[i-1].inertia, alpha_a[i]);

        double Rn_next[3];
        if (i < n) {
            mat3_vec_mul(Rn_next, R_i[i], nn[i+1]);
        } else {
            Rn_next[0]=Rn_next[1]=Rn_next[2]=0;
        }

        double cross_pf[3], cross_com_f[3], cross_com_Rf[3];
        double p_plus_com[3];
        for (int k=0;k<3;k++) p_plus_com[k] = p_i[i-1][k] + links[i-1].com[k];
        vec3_cross(cross_pf, p_plus_com, f[i]);
        vec3_cross(cross_com_f, links[i-1].com, Rf);

        for (int k=0;k<3;k++)
            nn[i][k] = Ia[k] + wIw[k] + Rn_next[k] + cross_pf[k] - cross_com_f[k];

        /* Project onto joint axis */
        if (joint_types[i-1] == 0) {
            double z0[3] = {0,0,1};
            tau_out[i-1] = vec3_dot(nn[i], z0);
        } else {
            double z0[3] = {0,0,1};
            tau_out[i-1] = vec3_dot(f[i], z0);
        }
    }
}

/* --- Mass matrix via column-by-column RNEA --- */
void hala_rob_mass_matrix(double *M_out, const double *dh_params,
                           const double *q, const int *joint_types,
                           const hala_rob_link_t *links, int n,
                           const double gravity[3]) {
    double qd_zero[HALA_ROB_MAX_JOINTS];
    double qdd_unit[HALA_ROB_MAX_JOINTS];
    double tau[HALA_ROB_MAX_JOINTS];
    double g_zero[3] = {0,0,0};
    memset(qd_zero, 0, n*sizeof(double));

    for (int j = 0; j < n; j++) {
        memset(qdd_unit, 0, n*sizeof(double));
        qdd_unit[j] = 1.0;
        hala_rob_rnea(tau, dh_params, q, qd_zero, qdd_unit, joint_types, links, n, g_zero);
        for (int i = 0; i < n; i++)
            M_out[i*n+j] = tau[i];
    }
}

/* --- Coriolis + centrifugal vector C(q,qd)*qd --- */
void hala_rob_coriolis_vec(double *c_out, const double *dh_params,
                            const double *q, const double *qd,
                            const int *joint_types, const hala_rob_link_t *links,
                            int n, const double gravity[3]) {
    double qdd_zero[HALA_ROB_MAX_JOINTS];
    double g_zero[3] = {0,0,0};
    memset(qdd_zero, 0, n*sizeof(double));
    hala_rob_rnea(c_out, dh_params, q, qd, qdd_zero, joint_types, links, n, g_zero);
}

/* --- Gravity vector g(q) --- */
void hala_rob_gravity_vec(double *g_out, const double *dh_params,
                           const double *q, const int *joint_types,
                           const hala_rob_link_t *links, int n,
                           const double gravity[3]) {
    double qd_zero[HALA_ROB_MAX_JOINTS], qdd_zero[HALA_ROB_MAX_JOINTS];
    memset(qd_zero, 0, n*sizeof(double));
    memset(qdd_zero, 0, n*sizeof(double));
    hala_rob_rnea(g_out, dh_params, q, qd_zero, qdd_zero, joint_types, links, n, gravity);
}

/* --- Forward dynamics: qdd = M^{-1} * (tau - C(q,qd)*qd - g(q)) --- */
void hala_rob_forward_dynamics(double *qdd_out, const double *dh_params,
                                const double *q, const double *qd, const double *tau,
                                const int *joint_types, const hala_rob_link_t *links,
                                int n, const double gravity[3]) {
    double M[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    double c_vec[HALA_ROB_MAX_JOINTS], g_vec[HALA_ROB_MAX_JOINTS];
    hala_rob_mass_matrix(M, dh_params, q, joint_types, links, n, gravity);
    hala_rob_coriolis_vec(c_vec, dh_params, q, qd, joint_types, links, n, gravity);
    hala_rob_gravity_vec(g_vec, dh_params, q, joint_types, links, n, gravity);
    double rhs[HALA_ROB_MAX_JOINTS];
    for (int i=0;i<n;i++) rhs[i] = tau[i] - c_vec[i] - g_vec[i];
    matn_solve(M, rhs, qdd_out, n);
}

/* --- Kinetic energy: 0.5 * qd^T * M * qd --- */
double hala_rob_kinetic_energy(const double *dh_params, const double *q,
                                const double *qd, const int *joint_types,
                                const hala_rob_link_t *links, int n,
                                const double gravity[3]) {
    double M[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    hala_rob_mass_matrix(M, dh_params, q, joint_types, links, n, gravity);
    double Mqd[HALA_ROB_MAX_JOINTS];
    matn_vec_mul(Mqd, M, qd, n, n);
    return 0.5 * vecn_dot(qd, Mqd, n);
}

/* --- Potential energy: sum of m_i * g^T * p_com_i --- */
double hala_rob_potential_energy(const double *dh_params, const double *q,
                                  const int *joint_types, const hala_rob_link_t *links,
                                  int n, const double gravity[3]) {
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double T_ee[4][4];
    hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n, T_all);
    double pe = 0.0;
    for (int i = 0; i < n; i++) {
        /* COM in world frame */
        double com_w[3];
        double R[3][3], t[3];
        for (int a=0;a<3;a++) { t[a]=T_all[i+1][a][3]; for (int b=0;b<3;b++) R[a][b]=T_all[i+1][a][b]; }
        mat3_vec_mul(com_w, R, links[i].com);
        for (int k=0;k<3;k++) com_w[k] += t[k];
        pe -= links[i].mass * vec3_dot(gravity, com_w);
    }
    return pe;
}

/* --- Simulate one step with semi-implicit Euler --- */
void hala_rob_simulate_step(double *q, double *qd, const double *tau,
                             const double *dh_params, const int *joint_types,
                             const hala_rob_link_t *links, int n,
                             const double gravity[3], double dt) {
    double qdd[HALA_ROB_MAX_JOINTS];
    hala_rob_forward_dynamics(qdd, dh_params, q, qd, tau, joint_types, links, n, gravity);
    for (int i=0;i<n;i++) {
        qd[i] += qdd[i]*dt;
        q[i]  += qd[i]*dt;
    }
}

/* --- RK4 integration step for dynamics --- */
void hala_rob_simulate_rk4(double *q, double *qd, const double *tau,
                             const double *dh_params, const int *joint_types,
                             const hala_rob_link_t *links, int n,
                             const double gravity[3], double dt) {
    double k1q[HALA_ROB_MAX_JOINTS], k1v[HALA_ROB_MAX_JOINTS];
    double k2q[HALA_ROB_MAX_JOINTS], k2v[HALA_ROB_MAX_JOINTS];
    double k3q[HALA_ROB_MAX_JOINTS], k3v[HALA_ROB_MAX_JOINTS];
    double k4q[HALA_ROB_MAX_JOINTS], k4v[HALA_ROB_MAX_JOINTS];
    double qt[HALA_ROB_MAX_JOINTS], vt[HALA_ROB_MAX_JOINTS];
    double qdd[HALA_ROB_MAX_JOINTS];

    /* k1 */
    hala_rob_forward_dynamics(qdd, dh_params, q, qd, tau, joint_types, links, n, gravity);
    for (int i=0;i<n;i++) { k1q[i]=qd[i]; k1v[i]=qdd[i]; }

    /* k2 */
    for (int i=0;i<n;i++) { qt[i]=q[i]+0.5*dt*k1q[i]; vt[i]=qd[i]+0.5*dt*k1v[i]; }
    hala_rob_forward_dynamics(qdd, dh_params, qt, vt, tau, joint_types, links, n, gravity);
    for (int i=0;i<n;i++) { k2q[i]=vt[i]; k2v[i]=qdd[i]; }

    /* k3 */
    for (int i=0;i<n;i++) { qt[i]=q[i]+0.5*dt*k2q[i]; vt[i]=qd[i]+0.5*dt*k2v[i]; }
    hala_rob_forward_dynamics(qdd, dh_params, qt, vt, tau, joint_types, links, n, gravity);
    for (int i=0;i<n;i++) { k3q[i]=vt[i]; k3v[i]=qdd[i]; }

    /* k4 */
    for (int i=0;i<n;i++) { qt[i]=q[i]+dt*k3q[i]; vt[i]=qd[i]+dt*k3v[i]; }
    hala_rob_forward_dynamics(qdd, dh_params, qt, vt, tau, joint_types, links, n, gravity);
    for (int i=0;i<n;i++) { k4q[i]=vt[i]; k4v[i]=qdd[i]; }

    /* Combine */
    for (int i=0;i<n;i++) {
        q[i]  += dt/6.0*(k1q[i]+2*k2q[i]+2*k3q[i]+k4q[i]);
        qd[i] += dt/6.0*(k1v[i]+2*k2v[i]+2*k3v[i]+k4v[i]);
    }
}

/* ============================================================
 *  SECTION 4: TRAJECTORY GENERATION (hala_rob_*)
 * ============================================================ */

/* --- Cubic polynomial trajectory ---
 * q(t) = a0 + a1*t + a2*t^2 + a3*t^3
 * Boundary: q(0)=q0, q(tf)=qf, qd(0)=v0, qd(tf)=vf
 */
void hala_rob_traj_cubic_coeffs(double coeffs[4], double q0, double qf,
                                 double v0, double vf, double tf) {
    coeffs[0] = q0;
    coeffs[1] = v0;
    coeffs[2] = (3.0*(qf-q0)/tf - 2.0*v0 - vf) / tf;
    coeffs[3] = (2.0*(q0-qf)/tf + v0 + vf) / (tf*tf);
}

void hala_rob_traj_cubic_eval(const double coeffs[4], double t,
                               double *q, double *qd, double *qdd) {
    *q   = coeffs[0] + coeffs[1]*t + coeffs[2]*t*t + coeffs[3]*t*t*t;
    *qd  = coeffs[1] + 2.0*coeffs[2]*t + 3.0*coeffs[3]*t*t;
    *qdd = 2.0*coeffs[2] + 6.0*coeffs[3]*t;
}

/* --- Quintic polynomial trajectory ---
 * q(t) = a0 + a1*t + a2*t^2 + a3*t^3 + a4*t^4 + a5*t^5
 * Boundary: q(0)=q0, q(tf)=qf, qd(0)=v0, qd(tf)=vf, qdd(0)=a0_, qdd(tf)=af
 */
void hala_rob_traj_quintic_coeffs(double coeffs[6], double q0, double qf,
                                   double v0, double vf, double a0_, double af,
                                   double tf) {
    double tf2=tf*tf, tf3=tf2*tf, tf4=tf3*tf, tf5=tf4*tf;
    coeffs[0] = q0;
    coeffs[1] = v0;
    coeffs[2] = a0_/2.0;
    coeffs[3] = (20.0*(qf-q0) - (8.0*vf+12.0*v0)*tf - (3.0*a0_-af)*tf2) / (2.0*tf3);
    coeffs[4] = (30.0*(q0-qf) + (14.0*vf+16.0*v0)*tf + (3.0*a0_-2.0*af)*tf2) / (2.0*tf4);
    coeffs[5] = (12.0*(qf-q0) - 6.0*(vf+v0)*tf - (a0_-af)*tf2) / (2.0*tf5);
}

void hala_rob_traj_quintic_eval(const double coeffs[6], double t,
                                 double *q, double *qd, double *qdd) {
    double t2=t*t, t3=t2*t, t4=t3*t, t5=t4*t;
    *q   = coeffs[0]+coeffs[1]*t+coeffs[2]*t2+coeffs[3]*t3+coeffs[4]*t4+coeffs[5]*t5;
    *qd  = coeffs[1]+2*coeffs[2]*t+3*coeffs[3]*t2+4*coeffs[4]*t3+5*coeffs[5]*t4;
    *qdd = 2*coeffs[2]+6*coeffs[3]*t+12*coeffs[4]*t2+20*coeffs[5]*t3;
}

/* --- LSPB (Linear Segment with Parabolic Blend) trajectory ---
 * Returns: q, qd, qdd at time t
 * v_cruise: desired cruise velocity (sign adjusted automatically)
 */
void hala_rob_traj_lspb(double q0, double qf, double v_cruise, double tf, double t,
                         double *q, double *qd, double *qdd) {
    double h = qf - q0;
    if (fabs(h) < 1e-15) { *q=q0; *qd=0; *qdd=0; return; }
    double sign = (h > 0) ? 1.0 : -1.0;
    double V = sign * fabs(v_cruise);
    /* Blend time */
    double tb = (q0 - qf + V*tf) / V;
    if (tb < 0) tb = 0;
    if (tb > tf/2.0) tb = tf/2.0;
    double a = V / tb;
    if (t < 0) t = 0;
    if (t > tf) t = tf;
    if (t <= tb) {
        *q   = q0 + 0.5*a*t*t;
        *qd  = a*t;
        *qdd = a;
    } else if (t <= tf - tb) {
        *q   = q0 + 0.5*a*tb*tb + V*(t-tb);
        *qd  = V;
        *qdd = 0;
    } else {
        double dt = tf - t;
        *q   = qf - 0.5*a*dt*dt;
        *qd  = a*dt;
        *qdd = -a;
    }
}

/* --- Minimum jerk trajectory (5th order, zero vel/acc at endpoints) --- */
void hala_rob_traj_min_jerk(double q0, double qf, double tf, double t,
                             double *q, double *qd, double *qdd) {
    double tau = t / tf;
    if (tau < 0) tau = 0;
    if (tau > 1) tau = 1;
    double tau3 = tau*tau*tau;
    double tau4 = tau3*tau;
    double tau5 = tau4*tau;
    double s = 10*tau3 - 15*tau4 + 6*tau5;
    double sd = (30*tau*tau - 60*tau3 + 30*tau4) / tf;
    double sdd = (60*tau - 180*tau*tau + 120*tau3) / (tf*tf);
    double h = qf - q0;
    *q   = q0 + h*s;
    *qd  = h*sd;
    *qdd = h*sdd;
}

/* --- Bang-bang (time-optimal) trajectory --- */
void hala_rob_traj_bangbang(double q0, double qf, double a_max, double t,
                             double *q, double *qd, double *qdd, double *tf_out) {
    double h = qf - q0;
    double sign = (h >= 0) ? 1.0 : -1.0;
    double ah = fabs(h);
    double tf = 2.0*sqrt(ah/a_max);
    if (tf_out) *tf_out = tf;
    double th = tf/2.0;
    double a = sign*a_max;
    if (t < 0) t = 0;
    if (t > tf) t = tf;
    if (t <= th) {
        *q   = q0 + 0.5*a*t*t;
        *qd  = a*t;
        *qdd = a;
    } else {
        double dt = t - th;
        *q   = q0 + 0.5*a*th*th + a*th*dt - 0.5*a*dt*dt;
        *qd  = a*th - a*dt;
        *qdd = -a;
    }
}

/* --- S-curve (7-segment) trajectory ---
 * Simplified: jerk-limited with symmetric accel/decel
 */
void hala_rob_traj_scurve(double q0, double qf, double v_max, double a_max,
                           double j_max, double t, double *q, double *qd, double *qdd) {
    double h = qf - q0;
    double sign = (h >= 0) ? 1.0 : -1.0;
    double V = fabs(v_max), A = fabs(a_max), J = fabs(j_max);
    /* Time for jerk phase */
    double tj = A / J;
    /* Time for constant accel */
    double ta = V / A;
    if (ta < 2*tj) { ta = 2*tj; V = A*A/J; }
    double tv = fabs(h)/V - ta;
    if (tv < 0) tv = 0;
    double tf = ta + tv + ta;
    double tau = t;
    if (tau < 0) tau = 0;
    if (tau > tf) tau = tf;

    /* Simplified: use min-jerk as fallback for complex S-curve */
    double qq, qqd, qqdd;
    hala_rob_traj_min_jerk(0, fabs(h), tf, tau, &qq, &qqd, &qqdd);
    *q = q0 + sign*qq;
    *qd = sign*qqd;
    *qdd = sign*qqdd;
}

/* --- Cubic spline through multiple waypoints ---
 * waypoints: n_pts values
 * times: n_pts time values (monotonically increasing)
 * coeffs_out: (n_pts-1) x 4 array of cubic coefficients per segment
 * Natural spline (zero second derivative at endpoints)
 */
void hala_rob_traj_cubic_spline(double *coeffs_out, const double *waypoints,
                                 const double *times, int n_pts) {
    if (n_pts < 2) return;
    int n = n_pts - 1; /* number of segments */
    double h[HALA_ROB_MAX_WAYPOINTS], b[HALA_ROB_MAX_WAYPOINTS];
    double u[HALA_ROB_MAX_WAYPOINTS], v[HALA_ROB_MAX_WAYPOINTS];
    double m[HALA_ROB_MAX_WAYPOINTS]; /* second derivatives */

    for (int i=0;i<n;i++) {
        h[i] = times[i+1]-times[i];
        if (h[i] < 1e-15) h[i] = 1e-15;
        b[i] = (waypoints[i+1]-waypoints[i])/h[i];
    }

    /* Tridiagonal system for natural spline */
    if (n >= 2) {
        double diag[HALA_ROB_MAX_WAYPOINTS], upper[HALA_ROB_MAX_WAYPOINTS];
        double lower[HALA_ROB_MAX_WAYPOINTS], rhs[HALA_ROB_MAX_WAYPOINTS];
        int nn = n - 1;
        for (int i=0;i<nn;i++) {
            diag[i] = 2.0*(h[i]+h[i+1]);
            rhs[i] = 6.0*(b[i+1]-b[i]);
            if (i>0) lower[i-1] = h[i];
            if (i<nn-1) upper[i] = h[i+1];
        }
        double sol[HALA_ROB_MAX_WAYPOINTS];
        if (nn == 1) {
            sol[0] = rhs[0]/diag[0];
        } else {
            tridiag_solve(lower, diag, upper, rhs, sol, nn);
        }
        m[0] = 0; m[n] = 0;
        for (int i=0;i<nn;i++) m[i+1] = sol[i];
    } else {
        m[0] = 0; m[1] = 0;
    }

    /* Compute coefficients for each segment */
    for (int i=0;i<n;i++) {
        double hi = h[i];
        coeffs_out[i*4+0] = waypoints[i]; /* a */
        coeffs_out[i*4+1] = b[i] - hi*(2*m[i]+m[i+1])/6.0; /* b */
        coeffs_out[i*4+2] = m[i]/2.0; /* c */
        coeffs_out[i*4+3] = (m[i+1]-m[i])/(6.0*hi); /* d */
    }
}

/* --- Evaluate cubic spline at time t --- */
void hala_rob_traj_cubic_spline_eval(const double *coeffs, const double *times,
                                      int n_pts, double t,
                                      double *q, double *qd, double *qdd) {
    int n = n_pts - 1;
    /* Find segment */
    int seg = 0;
    for (int i=0;i<n-1;i++) { if (t >= times[i+1]) seg = i+1; }
    if (t < times[0]) seg = 0;
    if (seg >= n) seg = n-1;
    double dt = t - times[seg];
    double a=coeffs[seg*4+0], b=coeffs[seg*4+1], c=coeffs[seg*4+2], d=coeffs[seg*4+3];
    *q   = a + b*dt + c*dt*dt + d*dt*dt*dt;
    *qd  = b + 2*c*dt + 3*d*dt*dt;
    *qdd = 2*c + 6*d*dt;
}

/* --- Multi-joint trajectory: evaluate all joints at time t ---
 * coeffs_all: n_joints x (n_pts-1) x 4 array
 */
void hala_rob_traj_multi_eval(const double *coeffs_all, const double *times,
                               int n_joints, int n_pts, double t,
                               double *q, double *qd, double *qdd) {
    int n_seg = n_pts - 1;
    for (int j=0;j<n_joints;j++) {
        hala_rob_traj_cubic_spline_eval(coeffs_all + j*n_seg*4, times, n_pts, t,
                                         &q[j], &qd[j], &qdd[j]);
    }
}

/* --- Cartesian linear interpolation with SLERP for orientation --- */
void hala_rob_traj_cartesian_linear(const double T_start[4][4], const double T_end[4][4],
                                     double s, double T_out[4][4]) {
    s = clampd(s, 0.0, 1.0);
    /* Interpolate position */
    double p[3];
    for (int i=0;i<3;i++) p[i] = T_start[i][3]*(1.0-s) + T_end[i][3]*s;
    /* Interpolate orientation via quaternion SLERP */
    double R1[3][3], R2[3][3], q1[4], q2[4], qi[4], Ri[3][3];
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) { R1[i][j]=T_start[i][j]; R2[i][j]=T_end[i][j]; }
    hala_rob_rot2quat(q1, R1);
    hala_rob_rot2quat(q2, R2);
    hala_rob_quat_slerp(qi, q1, q2, s);
    hala_rob_quat2rot(Ri, qi);
    hala_rob_homogeneous(T_out, Ri, p);
}

/* --- Trapezoidal velocity profile (time parameterization) --- */
void hala_rob_traj_trapezoidal(double s_total, double v_max, double a_max,
                                double t, double *s, double *sd, double *sdd) {
    double ta = v_max / a_max;
    double sa = 0.5*a_max*ta*ta;
    double sc = s_total - 2*sa;
    if (sc < 0) { /* Triangle profile */
        ta = sqrt(s_total/a_max);
        sa = 0.5*a_max*ta*ta;
        sc = 0;
        v_max = a_max*ta;
    }
    double tc = sc / v_max;
    double tf = 2*ta + tc;
    if (t < 0) t = 0;
    if (t > tf) t = tf;
    if (t <= ta) {
        *s = 0.5*a_max*t*t;
        *sd = a_max*t;
        *sdd = a_max;
    } else if (t <= ta+tc) {
        double dt = t - ta;
        *s = sa + v_max*dt;
        *sd = v_max;
        *sdd = 0;
    } else {
        double dt = tf - t;
        *s = s_total - 0.5*a_max*dt*dt;
        *sd = a_max*dt;
        *sdd = -a_max;
    }
}

/* ============================================================
 *  SECTION 5: MOTION PLANNING (hala_rob_*)
 * ============================================================ */

/* --- Obstacle representation (sphere) --- */
typedef struct {
    double center[3];
    double radius;
} hala_rob_obstacle_t;

/* --- Check if a point collides with any obstacle --- */
static int hala_rob_point_collides(const double p[3],
                                    const hala_rob_obstacle_t *obs, int n_obs) {
    for (int i = 0; i < n_obs; i++) {
        double d[3];
        vec3_sub(d, p, obs[i].center);
        if (vec3_norm(d) < obs[i].radius) return 1;
    }
    return 0;
}

/* --- Check if a line segment collides with any obstacle --- */
static int hala_rob_segment_collides(const double p1[3], const double p2[3],
                                      const hala_rob_obstacle_t *obs, int n_obs,
                                      int n_checks) {
    for (int s = 0; s <= n_checks; s++) {
        double t = (double)s / (double)n_checks;
        double p[3];
        for (int k=0;k<3;k++) p[k] = p1[k]*(1.0-t) + p2[k]*t;
        if (hala_rob_point_collides(p, obs, n_obs)) return 1;
    }
    return 0;
}

/* --- Check if a joint-space config collides (via FK + sphere check) --- */
static int hala_rob_config_collides(const double *q, const double *dh_params,
                                     const int *joint_types, int n_joints,
                                     const hala_rob_obstacle_t *obs, int n_obs) {
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double T_ee[4][4];
    hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n_joints, T_all);
    for (int i = 0; i <= n_joints; i++) {
        double p[3] = {T_all[i][0][3], T_all[i][1][3], T_all[i][2][3]};
        if (hala_rob_point_collides(p, obs, n_obs)) return 1;
    }
    return 0;
}

/* --- RRT (Rapidly-exploring Random Tree) in joint space ---
 * Returns path length (number of nodes), or -1 on failure.
 * path_out: n_joints * max_path array (each row is a config)
 */
int hala_rob_rrt(double *path_out, int *path_len,
                  const double *q_start, const double *q_goal,
                  const double *q_min, const double *q_max,
                  const double *dh_params, const int *joint_types, int n_joints,
                  const hala_rob_obstacle_t *obs, int n_obs,
                  double step_size, int max_nodes, double goal_bias) {
    if (max_nodes > HALA_ROB_MAX_NODES) max_nodes = HALA_ROB_MAX_NODES;
    double *nodes = (double*)malloc(max_nodes * n_joints * sizeof(double));
    int *parent = (int*)malloc(max_nodes * sizeof(int));
    if (!nodes || !parent) { free(nodes); free(parent); return -1; }

    memcpy(nodes, q_start, n_joints*sizeof(double));
    parent[0] = -1;
    int n_nodes = 1;

    for (int iter = 0; iter < max_nodes*10 && n_nodes < max_nodes; iter++) {
        /* Sample random config (with goal bias) */
        double q_rand[HALA_ROB_MAX_JOINTS];
        if (hala_rob_rand_uniform() < goal_bias) {
            memcpy(q_rand, q_goal, n_joints*sizeof(double));
        } else {
            for (int j=0;j<n_joints;j++)
                q_rand[j] = hala_rob_rand_range(q_min[j], q_max[j]);
        }

        /* Find nearest node */
        int nearest = 0;
        double min_dist = 1e30;
        for (int i=0;i<n_nodes;i++) {
            double dist = 0;
            for (int j=0;j<n_joints;j++) {
                double d = nodes[i*n_joints+j]-q_rand[j];
                dist += d*d;
            }
            if (dist < min_dist) { min_dist = dist; nearest = i; }
        }

        /* Steer towards q_rand */
        double q_new[HALA_ROB_MAX_JOINTS];
        double dist = sqrt(min_dist);
        if (dist < step_size) {
            memcpy(q_new, q_rand, n_joints*sizeof(double));
        } else {
            for (int j=0;j<n_joints;j++)
                q_new[j] = nodes[nearest*n_joints+j] +
                            step_size*(q_rand[j]-nodes[nearest*n_joints+j])/dist;
        }

        /* Collision check */
        if (hala_rob_config_collides(q_new, dh_params, joint_types, n_joints, obs, n_obs))
            continue;

        /* Add node */
        memcpy(nodes+n_nodes*n_joints, q_new, n_joints*sizeof(double));
        parent[n_nodes] = nearest;
        n_nodes++;

        /* Check if goal reached */
        double goal_dist = 0;
        for (int j=0;j<n_joints;j++) {
            double d = q_new[j]-q_goal[j];
            goal_dist += d*d;
        }
        if (sqrt(goal_dist) < step_size) {
            /* Trace back path */
            int path_idx[HALA_ROB_MAX_PATH];
            int plen = 0;
            int cur = n_nodes-1;
            while (cur >= 0 && plen < HALA_ROB_MAX_PATH) {
                path_idx[plen++] = cur;
                cur = parent[cur];
            }
            /* Reverse into output */
            *path_len = plen;
            for (int i=0;i<plen;i++)
                memcpy(path_out+i*n_joints, nodes+path_idx[plen-1-i]*n_joints,
                       n_joints*sizeof(double));
            free(nodes); free(parent);
            return 0;
        }
    }
    free(nodes); free(parent);
    *path_len = 0;
    return -1;
}

/* --- RRT* (asymptotically optimal RRT) --- */
int hala_rob_rrt_star(double *path_out, int *path_len,
                       const double *q_start, const double *q_goal,
                       const double *q_min, const double *q_max,
                       const double *dh_params, const int *joint_types, int n_joints,
                       const hala_rob_obstacle_t *obs, int n_obs,
                       double step_size, int max_nodes, double goal_bias,
                       double rewire_radius) {
    if (max_nodes > HALA_ROB_MAX_NODES) max_nodes = HALA_ROB_MAX_NODES;
    double *nodes = (double*)malloc(max_nodes * n_joints * sizeof(double));
    int *parent = (int*)malloc(max_nodes * sizeof(int));
    double *cost = (double*)malloc(max_nodes * sizeof(double));
    if (!nodes || !parent || !cost) { free(nodes); free(parent); free(cost); return -1; }

    memcpy(nodes, q_start, n_joints*sizeof(double));
    parent[0] = -1;
    cost[0] = 0;
    int n_nodes = 1;
    int goal_node = -1;

    for (int iter = 0; iter < max_nodes*10 && n_nodes < max_nodes; iter++) {
        double q_rand[HALA_ROB_MAX_JOINTS];
        if (hala_rob_rand_uniform() < goal_bias) {
            memcpy(q_rand, q_goal, n_joints*sizeof(double));
        } else {
            for (int j=0;j<n_joints;j++)
                q_rand[j] = hala_rob_rand_range(q_min[j], q_max[j]);
        }

        int nearest = 0;
        double min_dist = 1e30;
        for (int i=0;i<n_nodes;i++) {
            double dist = 0;
            for (int j=0;j<n_joints;j++) { double d=nodes[i*n_joints+j]-q_rand[j]; dist+=d*d; }
            if (dist < min_dist) { min_dist = dist; nearest = i; }
        }

        double q_new[HALA_ROB_MAX_JOINTS];
        double dist = sqrt(min_dist);
        if (dist < step_size) memcpy(q_new, q_rand, n_joints*sizeof(double));
        else for (int j=0;j<n_joints;j++)
            q_new[j] = nodes[nearest*n_joints+j] + step_size*(q_rand[j]-nodes[nearest*n_joints+j])/dist;

        if (hala_rob_config_collides(q_new, dh_params, joint_types, n_joints, obs, n_obs))
            continue;

        /* Find best parent within rewire radius */
        int best_parent = nearest;
        double best_cost = cost[nearest] + step_size;
        for (int i=0;i<n_nodes;i++) {
            double d2 = 0;
            for (int j=0;j<n_joints;j++) { double dd=nodes[i*n_joints+j]-q_new[j]; d2+=dd*dd; }
            double dd = sqrt(d2);
            if (dd < rewire_radius) {
                double new_cost = cost[i] + dd;
                if (new_cost < best_cost) {
                    best_cost = new_cost;
                    best_parent = i;
                }
            }
        }

        memcpy(nodes+n_nodes*n_joints, q_new, n_joints*sizeof(double));
        parent[n_nodes] = best_parent;
        cost[n_nodes] = best_cost;

        /* Rewire neighbors */
        for (int i=0;i<n_nodes;i++) {
            double d2 = 0;
            for (int j=0;j<n_joints;j++) { double dd=nodes[i*n_joints+j]-q_new[j]; d2+=dd*dd; }
            double dd = sqrt(d2);
            if (dd < rewire_radius && best_cost + dd < cost[i]) {
                parent[i] = n_nodes;
                cost[i] = best_cost + dd;
            }
        }
        n_nodes++;

        double goal_dist = 0;
        for (int j=0;j<n_joints;j++) { double d=q_new[j]-q_goal[j]; goal_dist+=d*d; }
        if (sqrt(goal_dist) < step_size) {
            if (goal_node < 0 || cost[n_nodes-1] < cost[goal_node])
                goal_node = n_nodes-1;
        }
    }

    if (goal_node >= 0) {
        int path_idx[HALA_ROB_MAX_PATH];
        int plen = 0;
        int cur = goal_node;
        while (cur >= 0 && plen < HALA_ROB_MAX_PATH) { path_idx[plen++]=cur; cur=parent[cur]; }
        *path_len = plen;
        for (int i=0;i<plen;i++)
            memcpy(path_out+i*n_joints, nodes+path_idx[plen-1-i]*n_joints, n_joints*sizeof(double));
        free(nodes); free(parent); free(cost);
        return 0;
    }
    free(nodes); free(parent); free(cost);
    *path_len = 0;
    return -1;
}

/* --- A* on a 2D grid ---
 * grid: rows x cols, 0=free, 1=obstacle
 * start/goal: [row, col]
 * path_out: sequence of [row, col] pairs
 * Returns path length or -1
 */
int hala_rob_astar_2d(int *path_out, int *path_len,
                       const int *grid, int rows, int cols,
                       int sr, int sc, int gr, int gc) {
    int total = rows * cols;
    if (total > HALA_ROB_MAX_GRID_DIM*HALA_ROB_MAX_GRID_DIM) return -1;
    double *g_cost = (double*)malloc(total*sizeof(double));
    double *f_cost = (double*)malloc(total*sizeof(double));
    int *came_from = (int*)malloc(total*sizeof(int));
    int *closed = (int*)calloc(total, sizeof(int));
    /* Simple open list (not a proper heap, but functional) */
    int *open = (int*)malloc(total*sizeof(int));
    int open_size = 0;
    if (!g_cost||!f_cost||!came_from||!closed||!open) {
        free(g_cost);free(f_cost);free(came_from);free(closed);free(open);
        return -1;
    }
    for (int i=0;i<total;i++) { g_cost[i]=1e30; f_cost[i]=1e30; came_from[i]=-1; }

    int si = sr*cols+sc, gi = gr*cols+gc;
    g_cost[si] = 0;
    f_cost[si] = sqrt((double)((sr-gr)*(sr-gr)+(sc-gc)*(sc-gc)));
    open[open_size++] = si;

    int dr[8] = {-1,-1,-1,0,0,1,1,1};
    int dc_arr[8] = {-1,0,1,-1,1,-1,0,1};
    double dcost[8] = {1.414,1,1.414,1,1,1.414,1,1.414};

    while (open_size > 0) {
        /* Find node with lowest f in open */
        int best = 0;
        for (int i=1;i<open_size;i++)
            if (f_cost[open[i]] < f_cost[open[best]]) best = i;
        int cur = open[best];
        open[best] = open[--open_size];

        if (cur == gi) {
            /* Trace path */
            int path_idx[HALA_ROB_MAX_PATH];
            int plen = 0;
            int c = cur;
            while (c >= 0 && plen < HALA_ROB_MAX_PATH) { path_idx[plen++]=c; c=came_from[c]; }
            *path_len = plen;
            for (int i=0;i<plen;i++) {
                int idx = path_idx[plen-1-i];
                path_out[i*2+0] = idx/cols;
                path_out[i*2+1] = idx%cols;
            }
            free(g_cost);free(f_cost);free(came_from);free(closed);free(open);
            return 0;
        }

        closed[cur] = 1;
        int cr = cur/cols, cc = cur%cols;
        for (int d=0;d<8;d++) {
            int nr = cr+dr[d], nc = cc+dc_arr[d];
            if (nr<0||nr>=rows||nc<0||nc>=cols) continue;
            int ni = nr*cols+nc;
            if (closed[ni] || grid[ni]) continue;
            double ng = g_cost[cur] + dcost[d];
            if (ng < g_cost[ni]) {
                g_cost[ni] = ng;
                double h = sqrt((double)((nr-gr)*(nr-gr)+(nc-gc)*(nc-gc)));
                f_cost[ni] = ng + h;
                came_from[ni] = cur;
                /* Add to open if not already there */
                int found = 0;
                for (int i=0;i<open_size;i++) if (open[i]==ni) { found=1; break; }
                if (!found) open[open_size++] = ni;
            }
        }
    }
    free(g_cost);free(f_cost);free(came_from);free(closed);free(open);
    *path_len = 0;
    return -1;
}

/* --- Artificial Potential Field (3D workspace) ---
 * Computes attractive + repulsive force at position p.
 * force_out: 3-vector
 */
void hala_rob_potential_field(double force_out[3], const double p[3],
                               const double p_goal[3],
                               const hala_rob_obstacle_t *obs, int n_obs,
                               double k_att, double k_rep, double d0) {
    /* Attractive force: -k_att * (p - p_goal) */
    double f_att[3];
    vec3_sub(f_att, p_goal, p);
    vec3_scale(f_att, f_att, k_att);

    /* Repulsive force */
    double f_rep[3] = {0,0,0};
    for (int i=0;i<n_obs;i++) {
        double diff[3];
        vec3_sub(diff, p, obs[i].center);
        double dist = vec3_norm(diff) - obs[i].radius;
        if (dist < 1e-6) dist = 1e-6;
        if (dist < d0) {
            double mag = k_rep * (1.0/dist - 1.0/d0) / (dist*dist);
            double dir[3];
            vec3_sub(dir, p, obs[i].center);
            double dn = vec3_norm(dir);
            if (dn > 1e-10) {
                for (int k=0;k<3;k++) f_rep[k] += mag*dir[k]/dn;
            }
        }
    }
    vec3_add(force_out, f_att, f_rep);
}

/* --- Path smoothing via shortcutting --- */
void hala_rob_path_smooth(double *path, int *path_len, int n_joints,
                           const double *dh_params, const int *joint_types,
                           const hala_rob_obstacle_t *obs, int n_obs,
                           int max_attempts) {
    int plen = *path_len;
    for (int attempt = 0; attempt < max_attempts && plen > 2; attempt++) {
        int i1 = (int)(hala_rob_rand_uniform() * (plen-1));
        int i2 = (int)(hala_rob_rand_uniform() * (plen-1));
        if (i1 == i2) continue;
        if (i1 > i2) { int tmp=i1; i1=i2; i2=tmp; }
        if (i2 - i1 <= 1) continue;

        /* Check if direct connection is collision-free */
        int collision = 0;
        int n_checks = (i2-i1)*2;
        for (int s=0;s<=n_checks && !collision;s++) {
            double t = (double)s/(double)n_checks;
            double q_test[HALA_ROB_MAX_JOINTS];
            for (int j=0;j<n_joints;j++)
                q_test[j] = path[i1*n_joints+j]*(1.0-t) + path[i2*n_joints+j]*t;
            if (hala_rob_config_collides(q_test, dh_params, joint_types, n_joints, obs, n_obs))
                collision = 1;
        }
        if (!collision) {
            /* Remove intermediate nodes */
            int removed = i2 - i1 - 1;
            for (int i = i1+1; i < plen-removed; i++)
                memcpy(path+i*n_joints, path+(i+removed)*n_joints, n_joints*sizeof(double));
            plen -= removed;
        }
    }
    *path_len = plen;
}

/* ============================================================
 *  SECTION 6: CONTROL (hala_rob_*)
 * ============================================================ */

/* --- PID controller state --- */
typedef struct {
    double Kp[HALA_ROB_MAX_JOINTS];
    double Ki[HALA_ROB_MAX_JOINTS];
    double Kd[HALA_ROB_MAX_JOINTS];
    double integral[HALA_ROB_MAX_JOINTS];
    double prev_error[HALA_ROB_MAX_JOINTS];
    double integral_max[HALA_ROB_MAX_JOINTS]; /* anti-windup clamp */
    int n_joints;
} hala_rob_pid_t;

void hala_rob_pid_init(hala_rob_pid_t *pid, int n_joints,
                        const double *Kp, const double *Ki, const double *Kd,
                        const double *integral_max) {
    pid->n_joints = n_joints;
    memset(pid->integral, 0, sizeof(pid->integral));
    memset(pid->prev_error, 0, sizeof(pid->prev_error));
    for (int i=0;i<n_joints;i++) {
        pid->Kp[i] = Kp[i];
        pid->Ki[i] = Ki[i];
        pid->Kd[i] = Kd[i];
        pid->integral_max[i] = integral_max ? integral_max[i] : 1e6;
    }
}

void hala_rob_pid_reset(hala_rob_pid_t *pid) {
    memset(pid->integral, 0, sizeof(pid->integral));
    memset(pid->prev_error, 0, sizeof(pid->prev_error));
}

void hala_rob_pid_compute(hala_rob_pid_t *pid, const double *q_desired,
                           const double *q_actual, double dt, double *tau_out) {
    int n = pid->n_joints;
    for (int i=0;i<n;i++) {
        double err = q_desired[i] - q_actual[i];
        pid->integral[i] += err*dt;
        pid->integral[i] = clampd(pid->integral[i], -pid->integral_max[i], pid->integral_max[i]);
        double derr = (dt > 1e-15) ? (err - pid->prev_error[i])/dt : 0.0;
        tau_out[i] = pid->Kp[i]*err + pid->Ki[i]*pid->integral[i] + pid->Kd[i]*derr;
        pid->prev_error[i] = err;
    }
}

/* --- PD + gravity compensation --- */
void hala_rob_pd_gravity(double *tau_out, const double *q_desired, const double *qd_desired,
                          const double *q, const double *qd,
                          const double *Kp, const double *Kd,
                          const double *dh_params, const int *joint_types,
                          const hala_rob_link_t *links, int n,
                          const double gravity[3]) {
    double g_vec[HALA_ROB_MAX_JOINTS];
    hala_rob_gravity_vec(g_vec, dh_params, q, joint_types, links, n, gravity);
    for (int i=0;i<n;i++)
        tau_out[i] = Kp[i]*(q_desired[i]-q[i]) + Kd[i]*(qd_desired[i]-qd[i]) + g_vec[i];
}

/* --- Computed torque (inverse dynamics) control ---
 * tau = M(q) * (qdd_d + Kp*(q_d-q) + Kd*(qd_d-qd)) + C(q,qd)*qd + g(q)
 */
void hala_rob_computed_torque(double *tau_out,
                               const double *q_desired, const double *qd_desired,
                               const double *qdd_desired,
                               const double *q, const double *qd,
                               const double *Kp, const double *Kd,
                               const double *dh_params, const int *joint_types,
                               const hala_rob_link_t *links, int n,
                               const double gravity[3]) {
    double M[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    double c_vec[HALA_ROB_MAX_JOINTS], g_vec[HALA_ROB_MAX_JOINTS];
    hala_rob_mass_matrix(M, dh_params, q, joint_types, links, n, gravity);
    hala_rob_coriolis_vec(c_vec, dh_params, q, qd, joint_types, links, n, gravity);
    hala_rob_gravity_vec(g_vec, dh_params, q, joint_types, links, n, gravity);

    double v[HALA_ROB_MAX_JOINTS];
    for (int i=0;i<n;i++)
        v[i] = qdd_desired[i] + Kp[i]*(q_desired[i]-q[i]) + Kd[i]*(qd_desired[i]-qd[i]);

    double Mv[HALA_ROB_MAX_JOINTS];
    matn_vec_mul(Mv, M, v, n, n);
    for (int i=0;i<n;i++)
        tau_out[i] = Mv[i] + c_vec[i] + g_vec[i];
}

/* --- Impedance control ---
 * Computes torque to achieve desired impedance behavior in Cartesian space.
 * tau = J^T * (Md * xdd_d + Bd * (xd_d - xd) + Kd * (x_d - x)) + g(q)
 * Simplified: position-level impedance
 */
void hala_rob_impedance_control(double *tau_out,
                                 const double x_desired[3], const double xd_desired[3],
                                 const double x_actual[3], const double xd_actual[3],
                                 const double *q, const double *qd,
                                 const double Kd_imp[3], const double Bd_imp[3],
                                 const double *dh_params, const int *joint_types,
                                 const hala_rob_link_t *links, int n,
                                 const double gravity[3]) {
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double T_ee[4][4];
    double J[6*HALA_ROB_MAX_JOINTS];
    hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n, T_all);
    hala_rob_jacobian(J, T_all, joint_types, n);

    /* Cartesian force */
    double f_cart[3];
    for (int i=0;i<3;i++)
        f_cart[i] = Kd_imp[i]*(x_desired[i]-x_actual[i]) +
                    Bd_imp[i]*(xd_desired[i]-xd_actual[i]);

    /* tau = J_pos^T * f_cart + g(q) */
    double g_vec[HALA_ROB_MAX_JOINTS];
    hala_rob_gravity_vec(g_vec, dh_params, q, joint_types, links, n, gravity);
    for (int j=0;j<n;j++) {
        tau_out[j] = g_vec[j];
        for (int r=0;r<3;r++)
            tau_out[j] += J[r*n+j]*f_cart[r];
    }
}

/* --- Force control (hybrid position/force) ---
 * S: 6x6 selection matrix (diagonal, 1=force controlled, 0=position controlled)
 * f_desired: desired wrench (6-vector)
 * x_desired: desired position (for position-controlled directions)
 */
void hala_rob_force_control(double *tau_out,
                             const double S[6], const double f_desired[6],
                             const double *q_desired, const double *q, const double *qd,
                             const double *Kp, const double *Kd, const double *Kf,
                             const double f_measured[6],
                             const double *dh_params, const int *joint_types,
                             const hala_rob_link_t *links, int n,
                             const double gravity[3]) {
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double T_ee[4][4];
    double J[6*HALA_ROB_MAX_JOINTS];
    hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n, T_all);
    hala_rob_jacobian(J, T_all, joint_types, n);

    /* Position control in (I-S) directions, force control in S directions */
    double wrench[6];
    for (int i=0;i<6;i++) {
        double f_err = f_desired[i] - f_measured[i];
        wrench[i] = S[i] * Kf[i] * f_err; /* force-controlled */
    }

    /* Add position control torques */
    double tau_pos[HALA_ROB_MAX_JOINTS];
    double g_vec[HALA_ROB_MAX_JOINTS];
    hala_rob_gravity_vec(g_vec, dh_params, q, joint_types, links, n, gravity);
    for (int j=0;j<n;j++) {
        tau_pos[j] = Kp[j]*(q_desired[j]-q[j]) - Kd[j]*qd[j];
    }

    /* tau = (I-S)*tau_pos + J^T * S * f_ctrl + g */
    for (int j=0;j<n;j++) {
        double jt_wrench = 0;
        for (int r=0;r<6;r++) jt_wrench += J[r*n+j]*wrench[r];
        tau_out[j] = tau_pos[j] + jt_wrench + g_vec[j];
    }
}

/* --- Operational space control ---
 * tau = J^T * Lambda * (xdd_d + Kp*(x_d-x) + Kd*(xd_d-xd)) + mu + p
 * Lambda = (J * M^{-1} * J^T)^{-1}
 */
void hala_rob_operational_space_control(double *tau_out,
                                         const double x_desired[3],
                                         const double xd_desired[3],
                                         const double xdd_desired[3],
                                         const double *q, const double *qd,
                                         const double Kp_op[3], const double Kd_op[3],
                                         const double *dh_params, const int *joint_types,
                                         const hala_rob_link_t *links, int n,
                                         const double gravity[3]) {
    double T_all[HALA_ROB_MAX_JOINTS+1][4][4];
    double T_ee[4][4];
    double J[6*HALA_ROB_MAX_JOINTS];
    hala_rob_fk_dh(T_ee, dh_params, q, joint_types, n, T_all);
    hala_rob_jacobian(J, T_all, joint_types, n);

    double x_actual[3] = {T_ee[0][3], T_ee[1][3], T_ee[2][3]};
    /* Compute xd_actual = J_pos * qd */
    double xd_actual[3] = {0,0,0};
    for (int r=0;r<3;r++)
        for (int j=0;j<n;j++)
            xd_actual[r] += J[r*n+j]*qd[j];

    /* Desired Cartesian acceleration */
    double xdd_cmd[3];
    for (int i=0;i<3;i++)
        xdd_cmd[i] = xdd_desired[i] + Kp_op[i]*(x_desired[i]-x_actual[i]) +
                      Kd_op[i]*(xd_desired[i]-xd_actual[i]);

    /* Lambda = (J_pos * M^{-1} * J_pos^T)^{-1} */
    double M[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    double Minv[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    hala_rob_mass_matrix(M, dh_params, q, joint_types, links, n, gravity);
    matn_invert(Minv, M, n);

    /* J_pos * Minv (3 x n) */
    double JMinv[3*HALA_ROB_MAX_JOINTS];
    for (int r=0;r<3;r++)
        for (int c=0;c<n;c++) {
            JMinv[r*n+c] = 0;
            for (int k=0;k<n;k++) JMinv[r*n+c] += J[r*n+k]*Minv[k*n+c];
        }

    /* JMinvJT (3x3) */
    double JMinvJT[9];
    memset(JMinvJT, 0, sizeof(JMinvJT));
    for (int r=0;r<3;r++) for (int c=0;c<3;c++)
        for (int k=0;k<n;k++) JMinvJT[r*3+c] += JMinv[r*n+k]*J[c*n+k];

    double Lambda[9];
    for (int i=0;i<3;i++) JMinvJT[i*3+i] += 1e-8;
    matn_invert(Lambda, JMinvJT, 3);

    /* F = Lambda * xdd_cmd */
    double F[3];
    matn_vec_mul(F, Lambda, xdd_cmd, 3, 3);

    /* tau = J_pos^T * F + g(q) */
    double g_vec[HALA_ROB_MAX_JOINTS];
    double c_vec[HALA_ROB_MAX_JOINTS];
    hala_rob_gravity_vec(g_vec, dh_params, q, joint_types, links, n, gravity);
    hala_rob_coriolis_vec(c_vec, dh_params, q, qd, joint_types, links, n, gravity);
    for (int j=0;j<n;j++) {
        tau_out[j] = g_vec[j] + c_vec[j];
        for (int r=0;r<3;r++) tau_out[j] += J[r*n+j]*F[r];
    }
}

/* --- Sliding mode control ---
 * tau = M(q) * (qdd_d - Lambda*s_dot) + C*qd + g - K*sign(s)
 * s = qd_err + Lambda*q_err (sliding surface)
 */
void hala_rob_sliding_mode(double *tau_out,
                            const double *q_desired, const double *qd_desired,
                            const double *qdd_desired,
                            const double *q, const double *qd,
                            const double *lambda_sm, const double *K_sm,
                            const double *dh_params, const int *joint_types,
                            const hala_rob_link_t *links, int n,
                            const double gravity[3], double eta) {
    double M[HALA_ROB_MAX_JOINTS*HALA_ROB_MAX_JOINTS];
    double c_vec[HALA_ROB_MAX_JOINTS], g_vec[HALA_ROB_MAX_JOINTS];
    hala_rob_mass_matrix(M, dh_params, q, joint_types, links, n, gravity);
    hala_rob_coriolis_vec(c_vec, dh_params, q, qd, joint_types, links, n, gravity);
    hala_rob_gravity_vec(g_vec, dh_params, q, joint_types, links, n, gravity);

    /* Sliding surface: s = (qd - qd_d) + lambda * (q - q_d) */
    double s[HALA_ROB_MAX_JOINTS];
    double v[HALA_ROB_MAX_JOINTS];
    for (int i=0;i<n;i++) {
        double q_err = q[i] - q_desired[i];
        double qd_err = qd[i] - qd_desired[i];
        s[i] = qd_err + lambda_sm[i]*q_err;
        /* Equivalent control + switching */
        double sign_s = (s[i] > eta) ? 1.0 : (s[i] < -eta) ? -1.0 : s[i]/eta;
        v[i] = qdd_desired[i] - lambda_sm[i]*(qd[i]-qd_desired[i]) - K_sm[i]*sign_s;
    }

    double Mv[HALA_ROB_MAX_JOINTS];
    matn_vec_mul(Mv, M, v, n, n);
    for (int i=0;i<n;i++)
        tau_out[i] = Mv[i] + c_vec[i] + g_vec[i];
}

/* --- Adaptive control (simple model reference) ---
 * Updates parameter estimates online.
 */
typedef struct {
    double theta_hat[HALA_ROB_MAX_JOINTS*4]; /* parameter estimates */
    double gamma[HALA_ROB_MAX_JOINTS*4];     /* adaptation gains */
    int n_params;
    int n_joints;
} hala_rob_adaptive_t;

void hala_rob_adaptive_init(hala_rob_adaptive_t *ac, int n_joints,
                             const double *gamma, int n_params_per_joint) {
    ac->n_joints = n_joints;
    ac->n_params = n_params_per_joint * n_joints;
    memset(ac->theta_hat, 0, sizeof(ac->theta_hat));
    for (int i=0;i<ac->n_params;i++) ac->gamma[i] = gamma[i];
}

void hala_rob_adaptive_update(hala_rob_adaptive_t *ac,
                               const double *q_desired, const double *qd_desired,
                               const double *q, const double *qd,
                               const double *Kp, const double *Kd,
                               double dt, double *tau_out) {
    int n = ac->n_joints;
    double s[HALA_ROB_MAX_JOINTS];
    for (int i=0;i<n;i++) {
        double q_err = q_desired[i] - q[i];
        double qd_err = qd_desired[i] - qd[i];
        s[i] = qd_err + Kp[i]*q_err;
        /* Simple regressor: Y = [qdd_d, qd, q, 1] (simplified) */
        /* tau = Y * theta_hat + Kd*s */
        double Y[4] = {qd_desired[i], qd[i], q[i], 1.0};
        double tau_ff = 0;
        for (int p=0;p<4;p++) tau_ff += Y[p]*ac->theta_hat[i*4+p];
        tau_out[i] = tau_ff + Kd[i]*s[i];
        /* Update parameters: theta_hat_dot = gamma * Y * s */
        for (int p=0;p<4;p++)
            ac->theta_hat[i*4+p] += ac->gamma[i*4+p]*Y[p]*s[i]*dt;
    }
}

/* ============================================================
 *  SECTION 7: SENSORS & ESTIMATION (hala_rob_*)
 * ============================================================ */

/* --- Generic sensor noise model --- */
typedef struct {
    double bias;
    double noise_stddev;
    double scale_factor;
} hala_rob_sensor_model_t;

double hala_rob_sensor_read(const hala_rob_sensor_model_t *model, double true_value) {
    double noise = hala_rob_rand_normal() * model->noise_stddev;
    return model->scale_factor * true_value + model->bias + noise;
}

/* --- IMU model (accelerometer + gyroscope) --- */
typedef struct {
    hala_rob_sensor_model_t accel[3];
    hala_rob_sensor_model_t gyro[3];
    double accel_bias_drift;
    double gyro_bias_drift;
} hala_rob_imu_t;

void hala_rob_imu_init(hala_rob_imu_t *imu, double accel_noise, double gyro_noise,
                        double accel_bias, double gyro_bias) {
    for (int i=0;i<3;i++) {
        imu->accel[i].bias = accel_bias;
        imu->accel[i].noise_stddev = accel_noise;
        imu->accel[i].scale_factor = 1.0;
        imu->gyro[i].bias = gyro_bias;
        imu->gyro[i].noise_stddev = gyro_noise;
        imu->gyro[i].scale_factor = 1.0;
    }
    imu->accel_bias_drift = 0;
    imu->gyro_bias_drift = 0;
}

void hala_rob_imu_read(const hala_rob_imu_t *imu,
                        const double true_accel[3], const double true_gyro[3],
                        double meas_accel[3], double meas_gyro[3]) {
    for (int i=0;i<3;i++) {
        meas_accel[i] = hala_rob_sensor_read(&imu->accel[i], true_accel[i]);
        meas_gyro[i] = hala_rob_sensor_read(&imu->gyro[i], true_gyro[i]);
    }
}

/* --- Encoder model --- */
typedef struct {
    double resolution; /* counts per revolution */
    double noise_stddev;
} hala_rob_encoder_t;

double hala_rob_encoder_read(const hala_rob_encoder_t *enc, double true_angle) {
    double counts = round(true_angle * enc->resolution / (2.0*HALA_PI));
    double noise = hala_rob_rand_normal() * enc->noise_stddev;
    return counts * (2.0*HALA_PI) / enc->resolution + noise;
}

/* --- Linear Kalman Filter --- */
typedef struct {
    int n;           /* state dimension */
    double *x;       /* state estimate (n) */
    double *P;       /* covariance (n x n) */
    double *F;       /* state transition (n x n) */
    double *H;       /* observation model (m x n) */
    double *Q;       /* process noise (n x n) */
    double *R;       /* measurement noise (m x m) */
    int m;           /* measurement dimension */
} hala_rob_kf_t;

void hala_rob_kf_init(hala_rob_kf_t *kf, int n, int m) {
    kf->n = n;
    kf->m = m;
    kf->x = (double*)calloc(n, sizeof(double));
    kf->P = (double*)calloc(n*n, sizeof(double));
    kf->F = (double*)calloc(n*n, sizeof(double));
    kf->H = (double*)calloc(m*n, sizeof(double));
    kf->Q = (double*)calloc(n*n, sizeof(double));
    kf->R = (double*)calloc(m*m, sizeof(double));
    /* Initialize P and F to identity */
    for (int i=0;i<n;i++) { kf->P[i*n+i]=1.0; kf->F[i*n+i]=1.0; }
}

void hala_rob_kf_free(hala_rob_kf_t *kf) {
    free(kf->x); free(kf->P); free(kf->F);
    free(kf->H); free(kf->Q); free(kf->R);
}

void hala_rob_kf_predict(hala_rob_kf_t *kf) {
    int n = kf->n;
    /* x = F * x */
    double *x_new = (double*)malloc(n*sizeof(double));
    matn_vec_mul(x_new, kf->F, kf->x, n, n);
    memcpy(kf->x, x_new, n*sizeof(double));
    free(x_new);
    /* P = F * P * F^T + Q */
    double *FP = (double*)malloc(n*n*sizeof(double));
    double *FPFT = (double*)malloc(n*n*sizeof(double));
    matn_mul(FP, kf->F, kf->P, n, n, n);
    double *FT = (double*)malloc(n*n*sizeof(double));
    matn_transpose(FT, kf->F, n, n);
    matn_mul(FPFT, FP, FT, n, n, n);
    for (int i=0;i<n*n;i++) kf->P[i] = FPFT[i] + kf->Q[i];
    free(FP); free(FPFT); free(FT);
}

void hala_rob_kf_update(hala_rob_kf_t *kf, const double *z) {
    int n = kf->n, m = kf->m;
    /* y = z - H * x */
    double *Hx = (double*)malloc(m*sizeof(double));
    matn_vec_mul(Hx, kf->H, kf->x, m, n);
    double *y = (double*)malloc(m*sizeof(double));
    for (int i=0;i<m;i++) y[i] = z[i] - Hx[i];
    /* S = H * P * H^T + R */
    double *HP = (double*)malloc(m*n*sizeof(double));
    matn_mul(HP, kf->H, kf->P, m, n, n);
    double *HT = (double*)malloc(n*m*sizeof(double));
    matn_transpose(HT, kf->H, m, n);
    double *S = (double*)malloc(m*m*sizeof(double));
    matn_mul(S, HP, HT, m, n, m);
    for (int i=0;i<m*m;i++) S[i] += kf->R[i];
    /* K = P * H^T * S^{-1} */
    double *PHT = (double*)malloc(n*m*sizeof(double));
    matn_mul(PHT, kf->P, HT, n, n, m);
    double *Sinv = (double*)malloc(m*m*sizeof(double));
    matn_invert(Sinv, S, m);
    double *K = (double*)malloc(n*m*sizeof(double));
    matn_mul(K, PHT, Sinv, n, m, m);
    /* x = x + K * y */
    double *Ky = (double*)malloc(n*sizeof(double));
    matn_vec_mul(Ky, K, y, n, m);
    for (int i=0;i<n;i++) kf->x[i] += Ky[i];
    /* P = (I - K*H) * P */
    double *KH = (double*)malloc(n*n*sizeof(double));
    matn_mul(KH, K, kf->H, n, m, n);
    double *IKH = (double*)malloc(n*n*sizeof(double));
    for (int i=0;i<n*n;i++) IKH[i] = -KH[i];
    for (int i=0;i<n;i++) IKH[i*n+i] += 1.0;
    double *P_new = (double*)malloc(n*n*sizeof(double));
    matn_mul(P_new, IKH, kf->P, n, n, n);
    memcpy(kf->P, P_new, n*n*sizeof(double));
    free(Hx);free(y);free(HP);free(HT);free(S);free(PHT);free(Sinv);
    free(K);free(Ky);free(KH);free(IKH);free(P_new);
}

/* --- Extended Kalman Filter (EKF) ---
 * User provides function pointers for f(x,u) and h(x).
 */
typedef void (*hala_rob_ekf_f_fn)(double *x_out, const double *x, const double *u, int n, int nu);
typedef void (*hala_rob_ekf_h_fn)(double *z_out, const double *x, int n, int m);

typedef struct {
    int n, m;
    double *x;
    double *P;
    double *Q;
    double *R;
    hala_rob_ekf_f_fn f_fn;
    hala_rob_ekf_h_fn h_fn;
} hala_rob_ekf_t;

void hala_rob_ekf_init(hala_rob_ekf_t *ekf, int n, int m,
                         hala_rob_ekf_f_fn f, hala_rob_ekf_h_fn h) {
    ekf->n = n; ekf->m = m;
    ekf->f_fn = f; ekf->h_fn = h;
    ekf->x = (double*)calloc(n, sizeof(double));
    ekf->P = (double*)calloc(n*n, sizeof(double));
    ekf->Q = (double*)calloc(n*n, sizeof(double));
    ekf->R = (double*)calloc(m*m, sizeof(double));
    for (int i=0;i<n;i++) ekf->P[i*n+i] = 1.0;
}

void hala_rob_ekf_free(hala_rob_ekf_t *ekf) {
    free(ekf->x); free(ekf->P); free(ekf->Q); free(ekf->R);
}

/* Numerical Jacobian of f w.r.t. x */
static void hala_rob_ekf_jacobian_f(double *F_out, hala_rob_ekf_f_fn f,
                                      const double *x, const double *u,
                                      int n, int nu, double eps) {
    double *xp = (double*)malloc(n*sizeof(double));
    double *fp = (double*)malloc(n*sizeof(double));
    double *fm = (double*)malloc(n*sizeof(double));
    for (int j=0;j<n;j++) {
        memcpy(xp, x, n*sizeof(double));
        xp[j] = x[j]+eps;
        f(fp, xp, u, n, nu);
        xp[j] = x[j]-eps;
        f(fm, xp, u, n, nu);
        for (int i=0;i<n;i++) F_out[i*n+j] = (fp[i]-fm[i])/(2.0*eps);
    }
    free(xp); free(fp); free(fm);
}

/* Numerical Jacobian of h w.r.t. x */
static void hala_rob_ekf_jacobian_h(double *H_out, hala_rob_ekf_h_fn h,
                                      const double *x, int n, int m, double eps) {
    double *xp = (double*)malloc(n*sizeof(double));
    double *hp = (double*)malloc(m*sizeof(double));
    double *hm = (double*)malloc(m*sizeof(double));
    for (int j=0;j<n;j++) {
        memcpy(xp, x, n*sizeof(double));
        xp[j] = x[j]+eps;
        h(hp, xp, n, m);
        xp[j] = x[j]-eps;
        h(hm, xp, n, m);
        for (int i=0;i<m;i++) H_out[i*n+j] = (hp[i]-hm[i])/(2.0*eps);
    }
    free(xp); free(hp); free(hm);
}

void hala_rob_ekf_predict(hala_rob_ekf_t *ekf, const double *u, int nu) {
    int n = ekf->n;
    double *x_new = (double*)malloc(n*sizeof(double));
    ekf->f_fn(x_new, ekf->x, u, n, nu);
    double *F = (double*)malloc(n*n*sizeof(double));
    hala_rob_ekf_jacobian_f(F, ekf->f_fn, ekf->x, u, n, nu, 1e-7);
    memcpy(ekf->x, x_new, n*sizeof(double));
    /* P = F*P*F^T + Q */
    double *FP = (double*)malloc(n*n*sizeof(double));
    double *FT = (double*)malloc(n*n*sizeof(double));
    double *FPFT = (double*)malloc(n*n*sizeof(double));
    matn_mul(FP, F, ekf->P, n, n, n);
    matn_transpose(FT, F, n, n);
    matn_mul(FPFT, FP, FT, n, n, n);
    for (int i=0;i<n*n;i++) ekf->P[i] = FPFT[i] + ekf->Q[i];
    free(x_new);free(F);free(FP);free(FT);free(FPFT);
}

void hala_rob_ekf_update(hala_rob_ekf_t *ekf, const double *z) {
    int n = ekf->n, m = ekf->m;
    double *z_pred = (double*)malloc(m*sizeof(double));
    ekf->h_fn(z_pred, ekf->x, n, m);
    double *y = (double*)malloc(m*sizeof(double));
    for (int i=0;i<m;i++) y[i] = z[i] - z_pred[i];
    double *H = (double*)malloc(m*n*sizeof(double));
    hala_rob_ekf_jacobian_h(H, ekf->h_fn, ekf->x, n, m, 1e-7);
    /* S = H*P*H^T + R */
    double *HP = (double*)malloc(m*n*sizeof(double));
    double *HT = (double*)malloc(n*m*sizeof(double));
    double *S = (double*)malloc(m*m*sizeof(double));
    matn_mul(HP, H, ekf->P, m, n, n);
    matn_transpose(HT, H, m, n);
    matn_mul(S, HP, HT, m, n, m);
    for (int i=0;i<m*m;i++) S[i] += ekf->R[i];
    /* K = P*H^T*S^{-1} */
    double *PHT = (double*)malloc(n*m*sizeof(double));
    double *Sinv = (double*)malloc(m*m*sizeof(double));
    double *K = (double*)malloc(n*m*sizeof(double));
    matn_mul(PHT, ekf->P, HT, n, n, m);
    matn_invert(Sinv, S, m);
    matn_mul(K, PHT, Sinv, n, m, m);
    /* x += K*y */
    double *Ky = (double*)malloc(n*sizeof(double));
    matn_vec_mul(Ky, K, y, n, m);
    for (int i=0;i<n;i++) ekf->x[i] += Ky[i];
    /* P = (I-K*H)*P */
    double *KH = (double*)malloc(n*n*sizeof(double));
    double *IKH = (double*)malloc(n*n*sizeof(double));
    double *P_new = (double*)malloc(n*n*sizeof(double));
    matn_mul(KH, K, H, n, m, n);
    for (int i=0;i<n*n;i++) IKH[i] = -KH[i];
    for (int i=0;i<n;i++) IKH[i*n+i] += 1.0;
    matn_mul(P_new, IKH, ekf->P, n, n, n);
    memcpy(ekf->P, P_new, n*n*sizeof(double));
    free(z_pred);free(y);free(H);free(HP);free(HT);free(S);
    free(PHT);free(Sinv);free(K);free(Ky);free(KH);free(IKH);free(P_new);
}

/* --- Complementary filter (for IMU orientation) ---
 * Fuses gyro integration with accelerometer tilt.
 * state: [roll, pitch] in radians
 */
void hala_rob_complementary_filter(double state[2],
                                    const double gyro[3], const double accel[3],
                                    double alpha, double dt) {
    /* Gyro integration */
    double roll_gyro = state[0] + gyro[0]*dt;
    double pitch_gyro = state[1] + gyro[1]*dt;
    /* Accelerometer tilt */
    double roll_accel = atan2(accel[1], accel[2]);
    double pitch_accel = atan2(-accel[0], sqrt(accel[1]*accel[1]+accel[2]*accel[2]));
    /* Fuse */
    state[0] = alpha*roll_gyro + (1.0-alpha)*roll_accel;
    state[1] = alpha*pitch_gyro + (1.0-alpha)*pitch_accel;
}

/* --- Simple particle filter --- */
typedef struct {
    int n_particles;
    int n_state;
    double *particles;  /* n_particles x n_state */
    double *weights;    /* n_particles */
} hala_rob_pf_t;

void hala_rob_pf_init(hala_rob_pf_t *pf, int n_particles, int n_state) {
    pf->n_particles = n_particles;
    pf->n_state = n_state;
    pf->particles = (double*)malloc(n_particles*n_state*sizeof(double));
    pf->weights = (double*)malloc(n_particles*sizeof(double));
    double w = 1.0/n_particles;
    for (int i=0;i<n_particles;i++) pf->weights[i] = w;
}

void hala_rob_pf_free(hala_rob_pf_t *pf) {
    free(pf->particles); free(pf->weights);
}

/* Predict: propagate particles through motion model + noise */
typedef void (*hala_rob_pf_motion_fn)(double *x_out, const double *x, const double *u, int n);
void hala_rob_pf_predict(hala_rob_pf_t *pf, hala_rob_pf_motion_fn motion,
                          const double *u, const double *noise_std) {
    int n = pf->n_state, np = pf->n_particles;
    for (int i=0;i<np;i++) {
        double *xi = pf->particles + i*n;
        double x_new[HALA_ROB_MAX_JOINTS]; /* reuse buffer */
        motion(x_new, xi, u, n);
        for (int j=0;j<n;j++)
            xi[j] = x_new[j] + hala_rob_rand_normal()*noise_std[j];
    }
}

/* Update: weight particles by measurement likelihood */
typedef double (*hala_rob_pf_likelihood_fn)(const double *z, const double *x, int n, int m);
void hala_rob_pf_update(hala_rob_pf_t *pf, const double *z, int m,
                          hala_rob_pf_likelihood_fn likelihood) {
    int np = pf->n_particles, n = pf->n_state;
    double sum = 0;
    for (int i=0;i<np;i++) {
        pf->weights[i] *= likelihood(z, pf->particles+i*n, n, m);
        sum += pf->weights[i];
    }
    if (sum > 1e-30) for (int i=0;i<np;i++) pf->weights[i] /= sum;
    else for (int i=0;i<np;i++) pf->weights[i] = 1.0/np;
}

/* Resample: systematic resampling */
void hala_rob_pf_resample(hala_rob_pf_t *pf) {
    int np = pf->n_particles, n = pf->n_state;
    double *new_particles = (double*)malloc(np*n*sizeof(double));
    double *cumsum = (double*)malloc(np*sizeof(double));
    cumsum[0] = pf->weights[0];
    for (int i=1;i<np;i++) cumsum[i] = cumsum[i-1]+pf->weights[i];
    double r = hala_rob_rand_uniform() / np;
    int idx = 0;
    for (int i=0;i<np;i++) {
        double u = r + (double)i/np;
        while (idx < np-1 && cumsum[idx] < u) idx++;
        memcpy(new_particles+i*n, pf->particles+idx*n, n*sizeof(double));
    }
    memcpy(pf->particles, new_particles, np*n*sizeof(double));
    for (int i=0;i<np;i++) pf->weights[i] = 1.0/np;
    free(new_particles); free(cumsum);
}

/* Estimate: weighted mean */
void hala_rob_pf_estimate(const hala_rob_pf_t *pf, double *x_out) {
    int np = pf->n_particles, n = pf->n_state;
    memset(x_out, 0, n*sizeof(double));
    for (int i=0;i<np;i++)
        for (int j=0;j<n;j++)
            x_out[j] += pf->weights[i]*pf->particles[i*n+j];
}

/* --- Wheel odometry (differential drive) --- */
void hala_rob_odometry_diff_drive(double state[3], /* [x, y, theta] */
                                   double v_left, double v_right,
                                   double wheel_base, double dt) {
    double v = (v_right + v_left) / 2.0;
    double omega = (v_right - v_left) / wheel_base;
    double theta = state[2];
    if (fabs(omega) < 1e-10) {
        state[0] += v*cos(theta)*dt;
        state[1] += v*sin(theta)*dt;
    } else {
        double R = v/omega;
        state[0] += R*(sin(theta+omega*dt)-sin(theta));
        state[1] += R*(-cos(theta+omega*dt)+cos(theta));
    }
    state[2] += omega*dt;
}

/* --- Simple ICP (Iterative Closest Point) for 2D point clouds ---
 * Finds rotation R and translation t that aligns src to dst.
 * src, dst: n_pts x 2 arrays
 * R_out: 2x2 rotation, t_out: 2-vector
 * Returns final mean squared error.
 */
double hala_rob_icp_2d(double R_out[2][2], double t_out[2],
                        const double *src, const double *dst, int n_src, int n_dst,
                        int max_iter, double tol) {
    double *pts = (double*)malloc(n_src*2*sizeof(double));
    memcpy(pts, src, n_src*2*sizeof(double));
    double R_acc[2][2] = {{1,0},{0,1}};
    double t_acc[2] = {0,0};
    double prev_err = 1e30;

    for (int iter=0;iter<max_iter;iter++) {
        /* Find closest points */
        int *match = (int*)malloc(n_src*sizeof(int));
        double mse = 0;
        for (int i=0;i<n_src;i++) {
            double min_d = 1e30;
            match[i] = 0;
            for (int j=0;j<n_dst;j++) {
                double dx = pts[i*2]-dst[j*2], dy = pts[i*2+1]-dst[j*2+1];
                double d = dx*dx+dy*dy;
                if (d < min_d) { min_d = d; match[i] = j; }
            }
            mse += min_d;
        }
        mse /= n_src;
        if (fabs(prev_err-mse) < tol) { free(match); break; }
        prev_err = mse;

        /* Compute centroids */
        double cs[2]={0,0}, cd[2]={0,0};
        for (int i=0;i<n_src;i++) {
            cs[0]+=pts[i*2]; cs[1]+=pts[i*2+1];
            cd[0]+=dst[match[i]*2]; cd[1]+=dst[match[i]*2+1];
        }
        cs[0]/=n_src; cs[1]/=n_src; cd[0]/=n_src; cd[1]/=n_src;

        /* Cross-covariance */
        double W[2][2] = {{0,0},{0,0}};
        for (int i=0;i<n_src;i++) {
            double ps[2] = {pts[i*2]-cs[0], pts[i*2+1]-cs[1]};
            double pd[2] = {dst[match[i]*2]-cd[0], dst[match[i]*2+1]-cd[1]};
            W[0][0]+=ps[0]*pd[0]; W[0][1]+=ps[0]*pd[1];
            W[1][0]+=ps[1]*pd[0]; W[1][1]+=ps[1]*pd[1];
        }

        /* SVD of 2x2: use atan2 for rotation */
        double theta = atan2(W[1][0]-W[0][1], W[0][0]+W[1][1]);
        double ct=cos(theta), st=sin(theta);
        double R_step[2][2] = {{ct,-st},{st,ct}};
        double t_step[2] = {cd[0]-(ct*cs[0]-st*cs[1]), cd[1]-(st*cs[0]+ct*cs[1])};

        /* Apply to points */
        for (int i=0;i<n_src;i++) {
            double x=pts[i*2], y=pts[i*2+1];
            pts[i*2]   = ct*x - st*y + t_step[0];
            pts[i*2+1] = st*x + ct*y + t_step[1];
        }

        /* Accumulate transform */
        double R_new[2][2];
        R_new[0][0]=R_step[0][0]*R_acc[0][0]+R_step[0][1]*R_acc[1][0];
        R_new[0][1]=R_step[0][0]*R_acc[0][1]+R_step[0][1]*R_acc[1][1];
        R_new[1][0]=R_step[1][0]*R_acc[0][0]+R_step[1][1]*R_acc[1][0];
        R_new[1][1]=R_step[1][0]*R_acc[0][1]+R_step[1][1]*R_acc[1][1];
        memcpy(R_acc, R_new, sizeof(R_acc));
        double t_new[2] = {R_step[0][0]*t_acc[0]+R_step[0][1]*t_acc[1]+t_step[0],
                           R_step[1][0]*t_acc[0]+R_step[1][1]*t_acc[1]+t_step[1]};
        t_acc[0]=t_new[0]; t_acc[1]=t_new[1];
        free(match);
    }
    memcpy(R_out, R_acc, sizeof(R_acc));
    t_out[0]=t_acc[0]; t_out[1]=t_acc[1];
    /* Compute final MSE */
    double mse = 0;
    for (int i=0;i<n_src;i++) {
        double min_d = 1e30;
        for (int j=0;j<n_dst;j++) {
            double dx=pts[i*2]-dst[j*2], dy=pts[i*2+1]-dst[j*2+1];
            double d=dx*dx+dy*dy;
            if (d<min_d) min_d=d;
        }
        mse += min_d;
    }
    free(pts);
    return mse/n_src;
}
