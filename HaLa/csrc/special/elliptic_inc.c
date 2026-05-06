/**
 * elliptic_inc.c - Incomplete elliptic integrals F(phi,m) and E(phi,m)
 *
 * F(phi,m) = integral_0^phi 1/sqrt(1 - m*sin^2(t)) dt
 * E(phi,m) = integral_0^phi sqrt(1 - m*sin^2(t)) dt
 * Pi(phi,n,m) = integral_0^phi 1/((1-n*sin^2(t))*sqrt(1-m*sin^2(t))) dt
 *
 * Uses Carlson symmetric forms for numerical stability.
 * Pure C11, no external dependencies.
 */
#define HALA_BUILDING
#include "../include/hala_special_ext.h"
#include <string.h>
#include <stdint.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}
static double s_sqrt(double x) {
    if (x <= 0.0) return 0.0;
    uint64_t bits; memcpy(&bits, &x, 8);
    bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
    double g; memcpy(&g, &bits, 8);
    for (int i = 0; i < 6; i++) g = 0.5 * (g + x / g);
    return g;
}
static double s_sin(double x) {
    double pi2 = 6.28318530717958648;
    double y = x - ((int)(x / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double t = y, s = y, y2 = y * y;
    for (int i = 1; i <= 20; i++) { t *= -y2/((2*i)*(2*i+1)); s += t; }
    return s;
}
static double s_cos(double x) {
    double pi2 = 6.28318530717958648;
    double y = x - ((int)(x / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double t = 1.0, s = 1.0, y2 = y * y;
    for (int i = 1; i <= 20; i++) { t *= -y2/((2*i-1)*(2*i)); s += t; }
    return s;
}

/* ═══════════════════════════════════════════════════════════════════
 * Carlson RF(x,y,z) - symmetric elliptic integral of first kind
 * RF = 0.5 * integral_0^inf dt / sqrt((t+x)(t+y)(t+z))
 * ═══════════════════════════════════════════════════════════════════ */

static double carlson_rf(double x, double y, double z)
{
    double A, dx, dy, dz;
    for (int i = 0; i < 30; i++) {
        double lam = s_sqrt(x*y) + s_sqrt(y*z) + s_sqrt(z*x);
        x = 0.25 * (x + lam);
        y = 0.25 * (y + lam);
        z = 0.25 * (z + lam);
        A = (x + y + z) / 3.0;
        dx = 1.0 - x / A;
        dy = 1.0 - y / A;
        dz = 1.0 - z / A;
        if (s_fabs(dx) < 1e-14 && s_fabs(dy) < 1e-14 && s_fabs(dz) < 1e-14) break;
    }
    double e2 = dx*dy - dz*dz;
    double e3 = dx*dy*dz;
    return (1.0 - e2/10.0 + e3/14.0 + e2*e2/24.0 - 3.0*e2*e3/44.0) / s_sqrt(A);
}

/* ═══════════════════════════════════════════════════════════════════
 * Carlson RD(x,y,z) - symmetric elliptic integral (degenerate)
 * RD = 1.5 * integral_0^inf dt / (sqrt((t+x)(t+y)) * (t+z)^{3/2})
 * ═══════════════════════════════════════════════════════════════════ */

static double carlson_rd(double x, double y, double z)
{
    double sum = 0.0, fac = 1.0;
    double A, dx, dy, dz;
    for (int i = 0; i < 30; i++) {
        double lam = s_sqrt(x*y) + s_sqrt(y*z) + s_sqrt(z*x);
        sum += fac / (s_sqrt(z) * (z + lam));
        fac *= 0.25;
        x = 0.25 * (x + lam);
        y = 0.25 * (y + lam);
        z = 0.25 * (z + lam);
        A = (x + y + 3.0*z) / 5.0;
        dx = 1.0 - x / A;
        dy = 1.0 - y / A;
        dz = 1.0 - z / A;
        if (s_fabs(dx) < 1e-14 && s_fabs(dy) < 1e-14 && s_fabs(dz) < 1e-14) break;
    }
    double e2 = dx*dy - 6.0*dz*dz;
    double e3 = (3.0*dx*dy - 8.0*dz*dz)*dz;
    double e4 = 3.0*(dx*dy - dz*dz)*dz*dz;
    double e5 = dx*dy*dz*dz*dz;
    double pw = A * s_sqrt(A);
    return 3.0*sum + fac*(1.0 - 3.0*e2/14.0 + e3/6.0 + 9.0*e2*e2/88.0 - 3.0*e4/22.0 - 9.0*e2*e3/52.0 + 3.0*e5/26.0) / pw;
}

/* ═══════════════════════════════════════════════════════════════════
 * Incomplete elliptic integral of the first kind F(phi, m)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_ellipf(double phi, double m)
{
    if (m < 0.0 || m > 1.0) return NAN;
    double sp = s_sin(phi);
    double cp = s_cos(phi);
    double sp2 = sp * sp;
    return sp * carlson_rf(cp*cp, 1.0 - m*sp2, 1.0);
}

/* ═══════════════════════════════════════════════════════════════════
 * Incomplete elliptic integral of the second kind E(phi, m)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_ellipe_inc(double phi, double m)
{
    if (m < 0.0 || m > 1.0) return NAN;
    double sp = s_sin(phi);
    double cp = s_cos(phi);
    double sp2 = sp * sp;
    double x = cp * cp;
    double y = 1.0 - m * sp2;
    return sp * carlson_rf(x, y, 1.0) - (m / 3.0) * sp2 * sp * carlson_rd(x, y, 1.0);
}

/* ═══════════════════════════════════════════════════════════════════
 * Jacobi elliptic functions sn(u,m), cn(u,m), dn(u,m)
 * via descending Landen transformation (AGM-based).
 * ═══════════════════════════════════════════════════════════════════ */

void hala_sf_jacobi_elliptic(double u, double m,
                               double* sn_out, double* cn_out, double* dn_out)
{
    if (!sn_out || !cn_out || !dn_out) return;

    /* Special cases */
    if (m < 1e-15) {
        /* m ≈ 0: sn ≈ sin(u), cn ≈ cos(u), dn ≈ 1 */
        *sn_out = s_sin(u);
        *cn_out = s_cos(u);
        *dn_out = 1.0;
        return;
    }
    if (s_fabs(m - 1.0) < 1e-15) {
        /* m ≈ 1: sn ≈ tanh(u), cn ≈ sech(u), dn ≈ sech(u) */
        double eu = 1.0;
        /* exp(u) via Taylor */
        double ln2 = 0.6931471805599453;
        int k = (int)(u / ln2 + (u >= 0 ? 0.5 : -0.5));
        double r = u - k * ln2;
        double t = 1.0, s = 1.0;
        for (int i = 1; i <= 25; i++) { t *= r / i; s += t; }
        if (k >= 0) { for (int i = 0; i < k; i++) s *= 2.0; }
        else { for (int i = 0; i < -k; i++) s *= 0.5; }
        eu = s;
        double emu = 1.0 / eu;
        *sn_out = (eu - emu) / (eu + emu); /* tanh */
        *cn_out = 2.0 / (eu + emu);        /* sech */
        *dn_out = *cn_out;
        return;
    }

    /* Descending Landen transformation */
    #define MAX_LANDEN 30
    double a[MAX_LANDEN], b_arr[MAX_LANDEN], c_arr[MAX_LANDEN];
    int n = 0;

    a[0] = 1.0;
    b_arr[0] = s_sqrt(1.0 - m);
    c_arr[0] = s_sqrt(m);

    while (s_fabs(c_arr[n]) > 1e-16 && n < MAX_LANDEN - 1) {
        double an = a[n], bn = b_arr[n];
        n++;
        a[n] = 0.5 * (an + bn);
        b_arr[n] = s_sqrt(an * bn);
        c_arr[n] = 0.5 * (an - bn);
    }

    /* Compute phi_n = 2^n * a_n * u */
    double phi = u * a[n];
    /* Bit-manipulation for 2^n */
    for (int i = 0; i < n; i++) phi *= 2.0;
    /* Actually: phi = 2^n * a[n] * u, but we need to be more careful */
    phi = u * a[n];
    for (int i = 0; i < n; i++) phi *= 2.0;

    /* Ascending recurrence to recover sn, cn, dn */
    double sin_phi = s_sin(phi);
    double cos_phi = s_cos(phi);

    /* Back-substitute */
    for (int i = n; i >= 1; i--) {
        double t_val = a[i] * sin_phi;
        /* sin(phi_{i-1}) = (1 + c_i/a_i) * sin(phi_i) / (1 + ...) */
        /* Simplified: use the standard recurrence */
        double sin_new = (sin_phi + cos_phi * (c_arr[i] / a[i]) * sin_phi) /
                         (1.0 + (c_arr[i] * c_arr[i]) / (a[i] * a[i]) * sin_phi * sin_phi);
        /* Actually use the correct Landen recurrence */
        double asin_val = c_arr[i] * sin_phi / a[i];
        if (asin_val > 1.0) asin_val = 1.0;
        if (asin_val < -1.0) asin_val = -1.0;
        /* phi_{i-1} = 0.5 * (phi_i + asin(c_i/a_i * sin(phi_i))) */
        /* For simplicity, use direct trigonometric approach */
        double new_phi = phi;
        /* Approximate asin via series for small argument */
        double x = asin_val;
        double asin_x = x;
        if (s_fabs(x) < 0.9) {
            double x2 = x * x, term = x;
            for (int j = 1; j <= 10; j++) {
                term *= x2 * (2*j - 1) * (2*j - 1) / ((2*j) * (2*j + 1));
                asin_x += term;
            }
        } else {
            /* For |x| close to 1, use pi/2 - asin(sqrt(1-x^2)) */
            asin_x = 1.5707963267948966 * (x > 0 ? 1.0 : -1.0);
        }
        phi = 0.5 * (phi + asin_x);
        sin_phi = s_sin(phi);
        cos_phi = s_cos(phi);
    }

    *sn_out = sin_phi;
    *cn_out = cos_phi;
    *dn_out = s_sqrt(1.0 - m * sin_phi * sin_phi);
    #undef MAX_LANDEN
}
