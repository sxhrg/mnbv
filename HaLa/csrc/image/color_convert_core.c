/**
 * color_convert_core.c - Core color space conversion functions
 *
 * All functions operate on double arrays for maximum precision.
 */
#define HALA_BUILDING
#include "hala_pixel.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ======================================================================
 *  Static helpers
 * ====================================================================== */

static void mat3x3_mul(const double m[3][3], const double in[3], double out[3])
{
    out[0] = m[0][0]*in[0] + m[0][1]*in[1] + m[0][2]*in[2];
    out[1] = m[1][0]*in[0] + m[1][1]*in[1] + m[1][2]*in[2];
    out[2] = m[2][0]*in[0] + m[2][1]*in[1] + m[2][2]*in[2];
}

static void mat3x3_inverse(const double m[3][3], double inv[3][3])
{
    double det =
        m[0][0]*(m[1][1]*m[2][2] - m[1][2]*m[2][1]) -
        m[0][1]*(m[1][0]*m[2][2] - m[1][2]*m[2][0]) +
        m[0][2]*(m[1][0]*m[2][1] - m[1][1]*m[2][0]);
    double inv_det = 1.0 / det;

    inv[0][0] = (m[1][1]*m[2][2] - m[1][2]*m[2][1]) * inv_det;
    inv[0][1] = (m[0][2]*m[2][1] - m[0][1]*m[2][2]) * inv_det;
    inv[0][2] = (m[0][1]*m[1][2] - m[0][2]*m[1][1]) * inv_det;
    inv[1][0] = (m[1][2]*m[2][0] - m[1][0]*m[2][2]) * inv_det;
    inv[1][1] = (m[0][0]*m[2][2] - m[0][2]*m[2][0]) * inv_det;
    inv[1][2] = (m[0][2]*m[1][0] - m[0][0]*m[1][2]) * inv_det;
    inv[2][0] = (m[1][0]*m[2][1] - m[1][1]*m[2][0]) * inv_det;
    inv[2][1] = (m[0][1]*m[2][0] - m[0][0]*m[2][1]) * inv_det;
    inv[2][2] = (m[0][0]*m[1][1] - m[0][1]*m[1][0]) * inv_det;
}

/* D65 white point */
static const double D65_Xn = 0.95047;
static const double D65_Yn = 1.0;
static const double D65_Zn = 1.08883;

/* Lab helper: f(t) */
static double lab_f(double t)
{
    const double delta = 6.0 / 29.0;
    const double delta3 = delta * delta * delta;
    if (t > delta3)
        return cbrt(t);
    else
        return t / (3.0 * delta * delta) + 4.0 / 29.0;
}

/* Lab helper: f_inv(t) */
static double lab_f_inv(double t)
{
    const double delta = 6.0 / 29.0;
    if (t > delta)
        return t * t * t;
    else
        return 3.0 * delta * delta * (t - 4.0 / 29.0);
}

/* ======================================================================
 *  1-2. sRGB <-> Linear RGB
 * ====================================================================== */

void hala_srgb_to_linear(const double* srgb, double* linear)
{
    for (int i = 0; i < 3; i++) {
        double v = srgb[i];
        linear[i] = (v <= 0.04045)
            ? v / 12.92
            : pow((v + 0.055) / 1.055, 2.4);
    }
}

void hala_linear_to_srgb(const double* linear, double* srgb)
{
    for (int i = 0; i < 3; i++) {
        double v = linear[i];
        srgb[i] = (v <= 0.0031308)
            ? 12.92 * v
            : 1.055 * pow(v, 1.0 / 2.4) - 0.055;
    }
}

/* ======================================================================
 *  3-4. Linear RGB <-> XYZ (sRGB/D65 primaries)
 * ====================================================================== */

static const double srgb_to_xyz_mat[3][3] = {
    {0.4124564, 0.3575761, 0.1804375},
    {0.2126729, 0.7151522, 0.0721750},
    {0.0193339, 0.1191920, 0.9503041}
};

static const double xyz_to_srgb_mat[3][3] = {
    { 3.2404542, -1.5371385, -0.4985314},
    {-0.9692660,  1.8760108,  0.0415560},
    { 0.0556434, -0.2040259,  1.0572252}
};

void hala_rgb_to_xyz(const double* rgb, double* xyz)
{
    mat3x3_mul(srgb_to_xyz_mat, rgb, xyz);
}

void hala_xyz_to_rgb(const double* xyz, double* rgb)
{
    mat3x3_mul(xyz_to_srgb_mat, xyz, rgb);
}

/* ======================================================================
 *  5-6. XYZ <-> L*a*b*
 * ====================================================================== */

void hala_xyz_to_lab(const double* xyz, double* lab)
{
    double fx = lab_f(xyz[0] / D65_Xn);
    double fy = lab_f(xyz[1] / D65_Yn);
    double fz = lab_f(xyz[2] / D65_Zn);

    lab[0] = 116.0 * fy - 16.0;
    lab[1] = 500.0 * (fx - fy);
    lab[2] = 200.0 * (fy - fz);
}

void hala_lab_to_xyz(const double* lab, double* xyz)
{
    double L = lab[0];
    double a = lab[1];
    double b = lab[2];

    double fy = (L + 16.0) / 116.0;
    double fx = a / 500.0 + fy;
    double fz = fy - b / 200.0;

    xyz[0] = D65_Xn * lab_f_inv(fx);
    xyz[1] = D65_Yn * lab_f_inv(fy);
    xyz[2] = D65_Zn * lab_f_inv(fz);
}

/* ======================================================================
 *  7-8. XYZ <-> L*u*v*
 * ====================================================================== */

static double luv_u_prime(double X, double Y, double Z)
{
    double denom = X + 15.0*Y + 3.0*Z;
    if (denom == 0.0) return 0.0;
    return (4.0 * X) / denom;
}

static double luv_v_prime(double X, double Y, double Z)
{
    double denom = X + 15.0*Y + 3.0*Z;
    if (denom == 0.0) return 0.0;
    return (9.0 * Y) / denom;
}

void hala_xyz_to_luv(const double* xyz, double* luv)
{
    double X = xyz[0], Y = xyz[1], Z = xyz[2];
    double yr = Y / D65_Yn;

    double L;
    const double delta = 6.0 / 29.0;
    if (yr > delta * delta * delta)
        L = 116.0 * cbrt(yr) - 16.0;
    else
        L = (29.0/3.0) * (29.0/3.0) * (29.0/3.0) * yr;

    double un = luv_u_prime(D65_Xn, D65_Yn, D65_Zn);
    double vn = luv_v_prime(D65_Xn, D65_Yn, D65_Zn);
    double up = luv_u_prime(X, Y, Z);
    double vp = luv_v_prime(X, Y, Z);

    luv[0] = L;
    luv[1] = 13.0 * L * (up - un);
    luv[2] = 13.0 * L * (vp - vn);
}

void hala_luv_to_xyz(const double* luv, double* xyz)
{
    double L = luv[0], u = luv[1], v = luv[2];

    if (L == 0.0) {
        xyz[0] = xyz[1] = xyz[2] = 0.0;
        return;
    }

    double un = luv_u_prime(D65_Xn, D65_Yn, D65_Zn);
    double vn = luv_v_prime(D65_Xn, D65_Yn, D65_Zn);

    double up = u / (13.0 * L) + un;
    double vp = v / (13.0 * L) + vn;

    double Y;
    if (L > 8.0)
        Y = D65_Yn * pow((L + 16.0) / 116.0, 3.0);
    else
        Y = D65_Yn * L / ((29.0/3.0)*(29.0/3.0)*(29.0/3.0));

    double X = Y * (9.0 * up) / (4.0 * vp);
    double Z = Y * (12.0 - 3.0*up - 20.0*vp) / (4.0 * vp);

    xyz[0] = X;
    xyz[1] = Y;
    xyz[2] = Z;
}

/* ======================================================================
 *  9-10. L*a*b* <-> LCH
 * ====================================================================== */

void hala_lab_to_lch(const double* lab, double* lch)
{
    lch[0] = lab[0];
    lch[1] = sqrt(lab[1]*lab[1] + lab[2]*lab[2]);
    double h = atan2(lab[2], lab[1]) * (180.0 / M_PI);
    if (h < 0.0) h += 360.0;
    lch[2] = h;
}

void hala_lch_to_lab(const double* lch, double* lab)
{
    double h_rad = lch[2] * (M_PI / 180.0);
    lab[0] = lch[0];
    lab[1] = lch[1] * cos(h_rad);
    lab[2] = lch[1] * sin(h_rad);
}

/* ======================================================================
 *  11-12. RGB <-> HSV
 * ====================================================================== */

void hala_rgb_to_hsv(const double* rgb, double* hsv)
{
    double R = rgb[0], G = rgb[1], B = rgb[2];
    double cmax = R > G ? (R > B ? R : B) : (G > B ? G : B);
    double cmin = R < G ? (R < B ? R : B) : (G < B ? G : B);
    double delta = cmax - cmin;

    double H, S, V;
    V = cmax;

    if (delta == 0.0) {
        H = 0.0;
        S = 0.0;
    } else {
        S = delta / cmax;
        if (cmax == R)
            H = 60.0 * fmod((G - B) / delta, 6.0);
        else if (cmax == G)
            H = 60.0 * ((B - R) / delta + 2.0);
        else
            H = 60.0 * ((R - G) / delta + 4.0);
        if (H < 0.0) H += 360.0;
    }

    hsv[0] = H;
    hsv[1] = S;
    hsv[2] = V;
}

void hala_hsv_to_rgb(const double* hsv, double* rgb)
{
    double H = hsv[0], S = hsv[1], V = hsv[2];
    double C = V * S;
    double Hp = H / 60.0;
    double X = C * (1.0 - fabs(fmod(Hp, 2.0) - 1.0));
    double m = V - C;

    double R1, G1, B1;
    if (Hp < 1.0)      { R1 = C; G1 = X; B1 = 0; }
    else if (Hp < 2.0) { R1 = X; G1 = C; B1 = 0; }
    else if (Hp < 3.0) { R1 = 0; G1 = C; B1 = X; }
    else if (Hp < 4.0) { R1 = 0; G1 = X; B1 = C; }
    else if (Hp < 5.0) { R1 = X; G1 = 0; B1 = C; }
    else               { R1 = C; G1 = 0; B1 = X; }

    rgb[0] = R1 + m;
    rgb[1] = G1 + m;
    rgb[2] = B1 + m;
}

/* ======================================================================
 *  13-14. RGB <-> HSL
 * ====================================================================== */

void hala_rgb_to_hsl(const double* rgb, double* hsl)
{
    double R = rgb[0], G = rgb[1], B = rgb[2];
    double cmax = R > G ? (R > B ? R : B) : (G > B ? G : B);
    double cmin = R < G ? (R < B ? R : B) : (G < B ? G : B);
    double delta = cmax - cmin;

    double H, S, L;
    L = (cmax + cmin) / 2.0;

    if (delta == 0.0) {
        H = 0.0;
        S = 0.0;
    } else {
        S = delta / (1.0 - fabs(2.0*L - 1.0));
        if (cmax == R)
            H = 60.0 * fmod((G - B) / delta, 6.0);
        else if (cmax == G)
            H = 60.0 * ((B - R) / delta + 2.0);
        else
            H = 60.0 * ((R - G) / delta + 4.0);
        if (H < 0.0) H += 360.0;
    }

    hsl[0] = H;
    hsl[1] = S;
    hsl[2] = L;
}

void hala_hsl_to_rgb(const double* hsl, double* rgb)
{
    double H = hsl[0], S = hsl[1], L = hsl[2];

    if (S == 0.0) {
        rgb[0] = rgb[1] = rgb[2] = L;
        return;
    }

    double C = (1.0 - fabs(2.0*L - 1.0)) * S;
    double Hp = H / 60.0;
    double X = C * (1.0 - fabs(fmod(Hp, 2.0) - 1.0));
    double m = L - C / 2.0;

    double R1, G1, B1;
    if (Hp < 1.0)      { R1 = C; G1 = X; B1 = 0; }
    else if (Hp < 2.0) { R1 = X; G1 = C; B1 = 0; }
    else if (Hp < 3.0) { R1 = 0; G1 = C; B1 = X; }
    else if (Hp < 4.0) { R1 = 0; G1 = X; B1 = C; }
    else if (Hp < 5.0) { R1 = X; G1 = 0; B1 = C; }
    else               { R1 = C; G1 = 0; B1 = X; }

    rgb[0] = R1 + m;
    rgb[1] = G1 + m;
    rgb[2] = B1 + m;
}

/* ======================================================================
 *  15-16. RGB <-> YCbCr BT.601
 * ====================================================================== */

void hala_rgb_to_ycbcr_bt601(const double* rgb, double* ycbcr)
{
    double R = rgb[0], G = rgb[1], B = rgb[2];
    ycbcr[0] =  0.299    * R + 0.587    * G + 0.114    * B;
    ycbcr[1] = -0.168736 * R - 0.331264 * G + 0.5      * B;
    ycbcr[2] =  0.5      * R - 0.418688 * G - 0.081312 * B;
}

void hala_ycbcr_bt601_to_rgb(const double* ycbcr, double* rgb)
{
    double Y = ycbcr[0], Cb = ycbcr[1], Cr = ycbcr[2];
    rgb[0] = Y                + 1.402    * Cr;
    rgb[1] = Y - 0.344136 * Cb - 0.714136 * Cr;
    rgb[2] = Y + 1.772    * Cb;
}

/* ======================================================================
 *  17-18. RGB <-> YCbCr BT.709
 * ====================================================================== */

void hala_rgb_to_ycbcr_bt709(const double* rgb, double* ycbcr)
{
    double R = rgb[0], G = rgb[1], B = rgb[2];
    ycbcr[0] =  0.2126  * R + 0.7152  * G + 0.0722  * B;
    ycbcr[1] = (B - ycbcr[0]) / 1.8556;
    ycbcr[2] = (R - ycbcr[0]) / 1.5748;
}

void hala_ycbcr_bt709_to_rgb(const double* ycbcr, double* rgb)
{
    double Y = ycbcr[0], Cb = ycbcr[1], Cr = ycbcr[2];
    double R = Y + 1.5748 * Cr;
    double B = Y + 1.8556 * Cb;
    double G = (Y - 0.2126 * R - 0.0722 * B) / 0.7152;
    rgb[0] = R;
    rgb[1] = G;
    rgb[2] = B;
}

/* ======================================================================
 *  19-20. RGB <-> YCbCr BT.2020
 * ====================================================================== */

void hala_rgb_to_ycbcr_bt2020(const double* rgb, double* ycbcr)
{
    double R = rgb[0], G = rgb[1], B = rgb[2];
    double Y = 0.2627 * R + 0.6780 * G + 0.0593 * B;
    ycbcr[0] = Y;
    ycbcr[1] = (B - Y) / 1.8814;
    ycbcr[2] = (R - Y) / 1.4746;
}

void hala_ycbcr_bt2020_to_rgb(const double* ycbcr, double* rgb)
{
    double Y = ycbcr[0], Cb = ycbcr[1], Cr = ycbcr[2];
    double R = Y + 1.4746 * Cr;
    double B = Y + 1.8814 * Cb;
    double G = (Y - 0.2627 * R - 0.0593 * B) / 0.6780;
    rgb[0] = R;
    rgb[1] = G;
    rgb[2] = B;
}

/* ======================================================================
 *  21-22. RGB <-> CMY
 * ====================================================================== */

void hala_rgb_to_cmy(const double* rgb, double* cmy)
{
    cmy[0] = 1.0 - rgb[0];
    cmy[1] = 1.0 - rgb[1];
    cmy[2] = 1.0 - rgb[2];
}

void hala_cmy_to_rgb(const double* cmy, double* rgb)
{
    rgb[0] = 1.0 - cmy[0];
    rgb[1] = 1.0 - cmy[1];
    rgb[2] = 1.0 - cmy[2];
}

/* ======================================================================
 *  23-24. CMY <-> CMYK
 * ====================================================================== */

void hala_cmy_to_cmyk(const double* cmy, double* cmyk)
{
    double K = cmy[0];
    if (cmy[1] < K) K = cmy[1];
    if (cmy[2] < K) K = cmy[2];

    if (K >= 1.0) {
        cmyk[0] = 0.0;
        cmyk[1] = 0.0;
        cmyk[2] = 0.0;
        cmyk[3] = 1.0;
    } else {
        double inv = 1.0 / (1.0 - K);
        cmyk[0] = (cmy[0] - K) * inv;
        cmyk[1] = (cmy[1] - K) * inv;
        cmyk[2] = (cmy[2] - K) * inv;
        cmyk[3] = K;
    }
}

void hala_cmyk_to_cmy(const double* cmyk, double* cmy)
{
    double K = cmyk[3];
    cmy[0] = cmyk[0] * (1.0 - K) + K;
    cmy[1] = cmyk[1] * (1.0 - K) + K;
    cmy[2] = cmyk[2] * (1.0 - K) + K;
}

/* ======================================================================
 *  25-26. RGB <-> Oklab
 * ====================================================================== */

void hala_rgb_to_oklab(const double* rgb, double* oklab)
{
    /* Step 1: linear RGB -> LMS via M1 */
    static const double M1[3][3] = {
        {0.4122214708, 0.5363325363, 0.0514459929},
        {0.2119034982, 0.6806995451, 0.1073969566},
        {0.0883024619, 0.2817188376, 0.6299787005}
    };
    double lms[3];
    lms[0] = M1[0][0]*rgb[0] + M1[0][1]*rgb[1] + M1[0][2]*rgb[2];
    lms[1] = M1[1][0]*rgb[0] + M1[1][1]*rgb[1] + M1[1][2]*rgb[2];
    lms[2] = M1[2][0]*rgb[0] + M1[2][1]*rgb[1] + M1[2][2]*rgb[2];

    /* Step 2: cube root */
    double lms_g[3];
    lms_g[0] = cbrt(lms[0]);
    lms_g[1] = cbrt(lms[1]);
    lms_g[2] = cbrt(lms[2]);

    /* Step 3: LMS_g -> Oklab via M2 */
    static const double M2[3][3] = {
        { 0.2104542553,  0.7936177850, -0.0040720468},
        { 1.9779984951, -2.4285922050,  0.4505937099},
        { 0.0259040371,  0.7827717662, -0.8086757660}
    };
    oklab[0] = M2[0][0]*lms_g[0] + M2[0][1]*lms_g[1] + M2[0][2]*lms_g[2];
    oklab[1] = M2[1][0]*lms_g[0] + M2[1][1]*lms_g[1] + M2[1][2]*lms_g[2];
    oklab[2] = M2[2][0]*lms_g[0] + M2[2][1]*lms_g[1] + M2[2][2]*lms_g[2];
}

void hala_oklab_to_rgb(const double* oklab, double* rgb)
{
    /* Inverse M2 */
    static const double M2_inv[3][3] = {
        {1.0000000000,  0.3963377774,  0.2158037573},
        {1.0000000000, -0.1055613458, -0.0638541728},
        {1.0000000000, -0.0894841775, -1.2914855480}
    };
    double lms_g[3];
    lms_g[0] = M2_inv[0][0]*oklab[0] + M2_inv[0][1]*oklab[1] + M2_inv[0][2]*oklab[2];
    lms_g[1] = M2_inv[1][0]*oklab[0] + M2_inv[1][1]*oklab[1] + M2_inv[1][2]*oklab[2];
    lms_g[2] = M2_inv[2][0]*oklab[0] + M2_inv[2][1]*oklab[1] + M2_inv[2][2]*oklab[2];

    /* Cube */
    double lms[3];
    lms[0] = lms_g[0] * lms_g[0] * lms_g[0];
    lms[1] = lms_g[1] * lms_g[1] * lms_g[1];
    lms[2] = lms_g[2] * lms_g[2] * lms_g[2];

    /* Inverse M1 */
    static const double M1_inv[3][3] = {
        { 4.0767416621, -3.3077115913,  0.2309699292},
        {-1.2684380046,  2.6097574011, -0.3413193965},
        {-0.0041960863, -0.7034186147,  1.7076147010}
    };
    rgb[0] = M1_inv[0][0]*lms[0] + M1_inv[0][1]*lms[1] + M1_inv[0][2]*lms[2];
    rgb[1] = M1_inv[1][0]*lms[0] + M1_inv[1][1]*lms[1] + M1_inv[1][2]*lms[2];
    rgb[2] = M1_inv[2][0]*lms[0] + M1_inv[2][1]*lms[1] + M1_inv[2][2]*lms[2];
}

/* ======================================================================
 *  27-28. Oklab <-> OkLCH
 * ====================================================================== */

void hala_oklab_to_oklch(const double* oklab, double* oklch)
{
    oklch[0] = oklab[0];
    oklch[1] = sqrt(oklab[1]*oklab[1] + oklab[2]*oklab[2]);
    double h = atan2(oklab[2], oklab[1]) * (180.0 / M_PI);
    if (h < 0.0) h += 360.0;
    oklch[2] = h;
}

void hala_oklch_to_oklab(const double* oklch, double* oklab)
{
    double h_rad = oklch[2] * (M_PI / 180.0);
    oklab[0] = oklch[0];
    oklab[1] = oklch[1] * cos(h_rad);
    oklab[2] = oklch[1] * sin(h_rad);
}

/* ======================================================================
 *  Wide-gamut: helper to convert between gamuts via XYZ
 *  sRGB -> XYZ -> target, and target -> XYZ -> sRGB
 * ====================================================================== */

/* sRGB to XYZ matrix (same as srgb_to_xyz_mat above) */
/* XYZ to sRGB matrix (same as xyz_to_srgb_mat above) */

/* Rec.2020 */
static const double rec2020_to_xyz_mat[3][3] = {
    {0.6369580, 0.1446169, 0.1688810},
    {0.2627002, 0.6779981, 0.0593017},
    {0.0000000, 0.0280727, 1.0609851}
};

/* Display P3 */
static const double p3_to_xyz_mat[3][3] = {
    {0.4865709, 0.2656677, 0.1982173},
    {0.2289746, 0.6917385, 0.0792869},
    {0.0000000, 0.0451134, 1.0439444}
};

/* Adobe RGB */
static const double adobe_to_xyz_mat[3][3] = {
    {0.5767309, 0.1855540, 0.1881852},
    {0.2973769, 0.6273491, 0.0752741},
    {0.0270343, 0.0706872, 0.9911085}
};

/* ProPhoto RGB */
static const double prophoto_to_xyz_mat[3][3] = {
    {0.7977604, 0.1351917, 0.0313534},
    {0.2880711, 0.7118432, 0.0000857},
    {0.0000000, 0.0000000, 0.8251046}
};

static const double d65_to_d50_mat[3][3] = {
    { 1.0478112437,  0.0228866025, -0.0501269760},
    { 0.0295423983,  0.9904844035, -0.0170490956},
    {-0.0092344897,  0.0150436168,  0.7521316355}
};

static const double d50_to_d65_mat[3][3] = {
    { 0.9555766150, -0.0230393447,  0.0631636322},
    {-0.0282895442,  1.0099416174,  0.0210076550},
    { 0.0122981657, -0.0204830252,  1.3299098264}
};

/* Pre-computed inverse matrices for wide-gamut spaces */
static int s_wide_gamut_init = 0;
static double xyz_to_rec2020_mat[3][3];
static double xyz_to_p3_mat[3][3];
static double xyz_to_adobe_mat[3][3];
static double xyz_to_prophoto_mat[3][3];

static void ensure_wide_gamut_init(void)
{
    if (s_wide_gamut_init) return;
    mat3x3_inverse(rec2020_to_xyz_mat, xyz_to_rec2020_mat);
    mat3x3_inverse(p3_to_xyz_mat, xyz_to_p3_mat);
    mat3x3_inverse(adobe_to_xyz_mat, xyz_to_adobe_mat);
    mat3x3_inverse(prophoto_to_xyz_mat, xyz_to_prophoto_mat);
    s_wide_gamut_init = 1;
}

/* ======================================================================
 *  29. sRGB <-> Rec.2020
 * ====================================================================== */

void hala_rgb_to_rec2020(const double* rgb, double* rec2020)
{
    ensure_wide_gamut_init();
    double xyz[3];
    mat3x3_mul(srgb_to_xyz_mat, rgb, xyz);
    mat3x3_mul(xyz_to_rec2020_mat, xyz, rec2020);
}

void hala_rec2020_to_rgb(const double* rec2020, double* rgb)
{
    ensure_wide_gamut_init();
    double xyz[3];
    mat3x3_mul(rec2020_to_xyz_mat, rec2020, xyz);
    mat3x3_mul(xyz_to_srgb_mat, xyz, rgb);
}

/* ======================================================================
 *  30. sRGB <-> Display P3
 * ====================================================================== */

void hala_rgb_to_display_p3(const double* rgb, double* p3)
{
    ensure_wide_gamut_init();
    double xyz[3];
    mat3x3_mul(srgb_to_xyz_mat, rgb, xyz);
    mat3x3_mul(xyz_to_p3_mat, xyz, p3);
}

void hala_display_p3_to_rgb(const double* p3, double* rgb)
{
    ensure_wide_gamut_init();
    double xyz[3];
    mat3x3_mul(p3_to_xyz_mat, p3, xyz);
    mat3x3_mul(xyz_to_srgb_mat, xyz, rgb);
}

/* ======================================================================
 *  31. sRGB <-> Adobe RGB
 * ====================================================================== */

void hala_rgb_to_adobe_rgb(const double* rgb, double* adobe)
{
    ensure_wide_gamut_init();
    double xyz[3];
    mat3x3_mul(srgb_to_xyz_mat, rgb, xyz);
    mat3x3_mul(xyz_to_adobe_mat, xyz, adobe);
}

void hala_adobe_rgb_to_rgb(const double* adobe, double* rgb)
{
    ensure_wide_gamut_init();
    double xyz[3];
    mat3x3_mul(adobe_to_xyz_mat, adobe, xyz);
    mat3x3_mul(xyz_to_srgb_mat, xyz, rgb);
}

/* ======================================================================
 *  32. sRGB <-> ProPhoto RGB
 * ====================================================================== */

void hala_rgb_to_prophoto(const double* rgb, double* prophoto)
{
    ensure_wide_gamut_init();
    double xyz[3];
    double xyz_d50[3];
    mat3x3_mul(srgb_to_xyz_mat, rgb, xyz);
    mat3x3_mul(d65_to_d50_mat, xyz, xyz_d50);
    mat3x3_mul(xyz_to_prophoto_mat, xyz_d50, prophoto);
}

void hala_prophoto_to_rgb(const double* prophoto, double* rgb)
{
    ensure_wide_gamut_init();
    double xyz_d50[3];
    double xyz_d65[3];
    mat3x3_mul(prophoto_to_xyz_mat, prophoto, xyz_d50);
    mat3x3_mul(d50_to_d65_mat, xyz_d50, xyz_d65);
    mat3x3_mul(xyz_to_srgb_mat, xyz_d65, rgb);
}
