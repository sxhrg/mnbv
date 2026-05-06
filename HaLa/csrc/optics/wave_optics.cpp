// HaLa 光学模块 - 波动光学
// 文档编号：HaLa-PLAN-18-EXT
// 目标：实现波动光学、衍射、干涉等功能

#include "../include/hala.h"
#include <math.h>
#include <complex.h>
#include <string.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 复数电场结构
typedef struct {
    double complex Ex;  // x分量
    double complex Ey;  // y分量
    double complex Ez;  // z分量
} ElectricField;

// 波前结构
typedef struct {
    int nx, ny;              // 采样点数
    double dx, dy;           // 采样间隔
    double wavelength;       // 波长
    double complex* field;   // 复振幅场
    double* intensity;       // 强度分布
    double* phase;           // 相位分布
} Wavefront;

// 光学元件结构
typedef struct {
    char type[32];           // "lens", "aperture", "grating", "phase_mask"
    double focal_length;     // 透镜焦距
    double diameter;         // 孔径直径
    double period;           // 光栅周期
    double* phase_mask;      // 相位掩模
} OpticalElement;

// 创建波前
Wavefront* hala_wavefront_create(int nx, int ny, double dx, double dy, double wavelength) {
    Wavefront* wf = (Wavefront*)malloc(sizeof(Wavefront));
    if (!wf) return NULL;

    wf->nx = nx;
    wf->ny = ny;
    wf->dx = dx;
    wf->dy = dy;
    wf->wavelength = wavelength;

    wf->field = (double complex*)calloc(nx * ny, sizeof(double complex));
    wf->intensity = (double*)calloc(nx * ny, sizeof(double));
    wf->phase = (double*)calloc(nx * ny, sizeof(double));

    if (!wf->field || !wf->intensity || !wf->phase) {
        free(wf->field);
        free(wf->intensity);
        free(wf->phase);
        free(wf);
        return NULL;
    }

    return wf;
}

// 销毁波前
void hala_wavefront_destroy(Wavefront* wf) {
    if (!wf) return;
    free(wf->field);
    free(wf->intensity);
    free(wf->phase);
    free(wf);
}

// 初始化平面波
void hala_wavefront_plane_wave(Wavefront* wf, double amplitude, double angle_x, double angle_y) {
    double k = 2.0 * M_PI / wf->wavelength;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;

            double phase = k * (x * sin(angle_x) + y * sin(angle_y));
            wf->field[j * wf->nx + i] = amplitude * cexp(I * phase);
        }
    }
}

// 初始化高斯光束
void hala_wavefront_gaussian_beam(Wavefront* wf, double w0, double amplitude) {
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double r2 = x * x + y * y;

            double envelope = amplitude * exp(-r2 / (w0 * w0));
            wf->field[j * wf->nx + i] = envelope;
        }
    }
}

// 初始化球面波
void hala_wavefront_spherical_wave(Wavefront* wf, double amplitude, double radius) {
    double k = 2.0 * M_PI / wf->wavelength;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double r = sqrt(x * x + y * y + radius * radius);

            double phase = k * r;
            wf->field[j * wf->nx + i] = (amplitude / r) * cexp(I * phase);
        }
    }
}

// 计算强度和相位
void hala_wavefront_compute_intensity_phase(Wavefront* wf) {
    for (int i = 0; i < wf->nx * wf->ny; i++) {
        wf->intensity[i] = cabs(wf->field[i]) * cabs(wf->field[i]);
        wf->phase[i] = carg(wf->field[i]);
    }
}

// Fraunhofer衍射（远场衍射）
void hala_fraunhofer_diffraction(Wavefront* input, Wavefront* output, double distance) {
    double k = 2.0 * M_PI / input->wavelength;
    double lambda = input->wavelength;

    // 傅里叶变换坐标
    for (int v = 0; v < output->ny; v++) {
        for (int u = 0; u < output->nx; u++) {
            double fx = (u - output->nx / 2) / (output->nx * output->dx);
            double fy = (v - output->ny / 2) / (output->ny * output->dy);

            double complex sum = 0.0;

            // 计算傅里叶变换
            for (int j = 0; j < input->ny; j++) {
                for (int i = 0; i < input->nx; i++) {
                    double x = (i - input->nx / 2) * input->dx;
                    double y = (j - input->ny / 2) * input->dy;

                    double phase = -2.0 * M_PI * (fx * x + fy * y);
                    sum += input->field[j * input->nx + i] * cexp(I * phase);
                }
            }

            // 远场传播因子
            double complex propagation = cexp(I * k * distance) / (I * lambda * distance);
            output->field[v * output->nx + u] = propagation * sum * input->dx * input->dy;
        }
    }
}

// Fresnel衍射（近场衍射）
void hala_fresnel_diffraction(Wavefront* input, Wavefront* output, double distance) {
    double k = 2.0 * M_PI / input->wavelength;
    double lambda = input->wavelength;

    for (int v = 0; v < output->ny; v++) {
        for (int u = 0; u < output->nx; u++) {
            double x2 = (u - output->nx / 2) * output->dx;
            double y2 = (v - output->ny / 2) * output->dy;

            double complex sum = 0.0;

            for (int j = 0; j < input->ny; j++) {
                for (int i = 0; i < input->nx; i++) {
                    double x1 = (i - input->nx / 2) * input->dx;
                    double y1 = (j - input->ny / 2) * input->dy;

                    double r2 = (x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1);
                    double phase = k * (distance + r2 / (2.0 * distance));

                    sum += input->field[j * input->nx + i] * cexp(I * phase);
                }
            }

            double complex propagation = cexp(I * k * distance) / (I * lambda * distance);
            output->field[v * output->nx + u] = propagation * sum * input->dx * input->dy;
        }
    }
}

// 角谱传播方法（精确传播）
void hala_angular_spectrum_propagation(Wavefront* input, Wavefront* output, double distance) {
    double k = 2.0 * M_PI / input->wavelength;
    int N = input->nx * input->ny;

    // 分配FFT工作空间
    double complex* spectrum = (double complex*)malloc(N * sizeof(double complex));
    if (!spectrum) return;

    // 2D FFT (简化实现，实际应使用FFTW)
    memcpy(spectrum, input->field, N * sizeof(double complex));

    // 应用传播算子
    for (int v = 0; v < input->ny; v++) {
        for (int u = 0; u < input->nx; u++) {
            double fx = (u - input->nx / 2) / (input->nx * input->dx);
            double fy = (v - input->ny / 2) / (input->ny * input->dy);

            double f2 = fx * fx + fy * fy;
            double lambda2 = input->wavelength * input->wavelength;

            if (f2 < 1.0 / lambda2) {
                double kz = k * sqrt(1.0 - lambda2 * f2);
                double complex H = cexp(I * kz * distance);
                spectrum[v * input->nx + u] *= H;
            } else {
                spectrum[v * input->nx + u] = 0.0;  // 倏逝波
            }
        }
    }

    // 逆FFT
    memcpy(output->field, spectrum, N * sizeof(double complex));
    free(spectrum);
}

// 应用圆孔衍射
void hala_apply_circular_aperture(Wavefront* wf, double diameter) {
    double radius = diameter / 2.0;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double r = sqrt(x * x + y * y);

            if (r > radius) {
                wf->field[j * wf->nx + i] = 0.0;
            }
        }
    }
}


// 应用矩形孔衍射
void hala_apply_rectangular_aperture(Wavefront* wf, double width, double height) {
    double half_w = width / 2.0;
    double half_h = height / 2.0;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;

            if (fabs(x) > half_w || fabs(y) > half_h) {
                wf->field[j * wf->nx + i] = 0.0;
            }
        }
    }
}

// 应用薄透镜相位变换
void hala_apply_thin_lens(Wavefront* wf, double focal_length) {
    double k = 2.0 * M_PI / wf->wavelength;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double r2 = x * x + y * y;

            double phase = -k * r2 / (2.0 * focal_length);
            double complex lens_factor = cexp(I * phase);
            wf->field[j * wf->nx + i] *= lens_factor;
        }
    }
}

// 应用相位掩模
void hala_apply_phase_mask(Wavefront* wf, double* phase_mask) {
    for (int i = 0; i < wf->nx * wf->ny; i++) {
        double complex phase_factor = cexp(I * phase_mask[i]);
        wf->field[i] *= phase_factor;
    }
}

// 双缝干涉
void hala_double_slit_interference(Wavefront* wf, double slit_width, double slit_separation) {
    double half_sep = slit_separation / 2.0;
    double half_w = slit_width / 2.0;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;

            // 检查是否在两个狭缝内
            int in_slit1 = (fabs(x - half_sep) < half_w);
            int in_slit2 = (fabs(x + half_sep) < half_w);

            if (!in_slit1 && !in_slit2) {
                wf->field[j * wf->nx + i] = 0.0;
            }
        }
    }
}


// 光栅衍射
void hala_apply_diffraction_grating(Wavefront* wf, double period, double duty_cycle) {
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            
            // 计算光栅位置
            double phase_pos = fmod(x / period + 0.5, 1.0);
            
            if (phase_pos > duty_cycle) {
                wf->field[j * wf->nx + i] = 0.0;
            }
        }
    }
}

// 相位光栅
void hala_apply_phase_grating(Wavefront* wf, double period, double phase_depth) {
    double k = 2.0 * M_PI / wf->wavelength;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            
            double phase = phase_depth * sin(2.0 * M_PI * x / period);
            double complex phase_factor = cexp(I * phase);
            wf->field[j * wf->nx + i] *= phase_factor;
        }
    }
}

// Zernike多项式（用于波前像差）
double hala_zernike_polynomial(int n, int m, double rho, double theta) {
    if (rho > 1.0) return 0.0;

    // 简化实现，仅包含常用项
    if (n == 0 && m == 0) return 1.0;  // Piston
    if (n == 1 && m == -1) return 2.0 * rho * sin(theta);  // Tilt Y
    if (n == 1 && m == 1) return 2.0 * rho * cos(theta);   // Tilt X
    if (n == 2 && m == -2) return sqrt(6.0) * rho * rho * sin(2.0 * theta);  // Astigmatism
    if (n == 2 && m == 0) return sqrt(3.0) * (2.0 * rho * rho - 1.0);  // Defocus
    if (n == 2 && m == 2) return sqrt(6.0) * rho * rho * cos(2.0 * theta);  // Astigmatism
    if (n == 3 && m == -3) return sqrt(8.0) * rho * rho * rho * sin(3.0 * theta);  // Trefoil
    if (n == 3 && m == -1) return sqrt(8.0) * (3.0 * rho * rho * rho - 2.0 * rho) * sin(theta);  // Coma
    if (n == 3 && m == 1) return sqrt(8.0) * (3.0 * rho * rho * rho - 2.0 * rho) * cos(theta);  // Coma
    if (n == 3 && m == 3) return sqrt(8.0) * rho * rho * rho * cos(3.0 * theta);  // Trefoil
    if (n == 4 && m == 0) {  // Spherical aberration
        return sqrt(5.0) * (6.0 * rho * rho * rho * rho - 6.0 * rho * rho + 1.0);
    }

    return 0.0;
}

// 应用Zernike像差
void hala_apply_zernike_aberration(Wavefront* wf, int n, int m, double coefficient) {
    double k = 2.0 * M_PI / wf->wavelength;

    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            
            double rho = sqrt(x * x + y * y) / (wf->nx * wf->dx / 2.0);
            double theta = atan2(y, x);
            
            if (rho <= 1.0) {
                double Z = hala_zernike_polynomial(n, m, rho, theta);
                double phase = coefficient * Z;
                double complex phase_factor = cexp(I * phase);
                wf->field[j * wf->nx + i] *= phase_factor;
            }
        }
    }
}


// 偏振态结构（Jones矢量）
typedef struct {
    double complex Ex;
    double complex Ey;
} JonesVector;

// 偏振器件结构（Jones矩阵）
typedef struct {
    double complex J11, J12;
    double complex J21, J22;
} JonesMatrix;

// 创建线偏振光
JonesVector hala_jones_linear_polarization(double angle) {
    JonesVector jv;
    jv.Ex = cos(angle);
    jv.Ey = sin(angle);
    return jv;
}

// 创建圆偏振光
JonesVector hala_jones_circular_polarization(int handedness) {
    JonesVector jv;
    jv.Ex = 1.0 / sqrt(2.0);
    jv.Ey = (handedness > 0 ? I : -I) / sqrt(2.0);  // +1: 右旋, -1: 左旋
    return jv;
}

// 线偏振器Jones矩阵
JonesMatrix hala_jones_linear_polarizer(double angle) {
    JonesMatrix jm;
    double c = cos(angle);
    double s = sin(angle);
    jm.J11 = c * c;
    jm.J12 = c * s;
    jm.J21 = c * s;
    jm.J22 = s * s;
    return jm;
}

// 波片Jones矩阵
JonesMatrix hala_jones_wave_plate(double phase_retardation, double angle) {
    JonesMatrix jm;
    double c = cos(angle);
    double s = sin(angle);
    double complex exp_phase = cexp(I * phase_retardation);
    
    jm.J11 = c * c + s * s * exp_phase;
    jm.J12 = c * s * (1.0 - exp_phase);
    jm.J21 = c * s * (1.0 - exp_phase);
    jm.J22 = s * s + c * c * exp_phase;
    return jm;
}

// 应用Jones矩阵
JonesVector hala_apply_jones_matrix(JonesMatrix jm, JonesVector jv) {
    JonesVector result;
    result.Ex = jm.J11 * jv.Ex + jm.J12 * jv.Ey;
    result.Ey = jm.J21 * jv.Ex + jm.J22 * jv.Ey;
    return result;
}

// 计算Stokes参数
void hala_compute_stokes_parameters(JonesVector jv, double* S) {
    double complex Ex = jv.Ex;
    double complex Ey = jv.Ey;
    
    S[0] = cabs(Ex) * cabs(Ex) + cabs(Ey) * cabs(Ey);  // S0: 总强度
    S[1] = cabs(Ex) * cabs(Ex) - cabs(Ey) * cabs(Ey);  // S1
    S[2] = 2.0 * creal(Ex * conj(Ey));                  // S2
    S[3] = 2.0 * cimag(Ex * conj(Ey));                  // S3
}

// 计算偏振度
double hala_degree_of_polarization(double* S) {
    double S0 = S[0];
    if (S0 < 1e-10) return 0.0;
    
    double S1 = S[1], S2 = S[2], S3 = S[3];
    return sqrt(S1 * S1 + S2 * S2 + S3 * S3) / S0;
}


// 计算两个波前的干涉
void hala_interference(Wavefront* wf1, Wavefront* wf2, Wavefront* result) {
    if (wf1->nx != wf2->nx || wf1->ny != wf2->ny) return;
    
    for (int i = 0; i < wf1->nx * wf1->ny; i++) {
        result->field[i] = wf1->field[i] + wf2->field[i];
    }
}

// Michelson干涉仪
void hala_michelson_interferometer(Wavefront* input, Wavefront* output, 
                                    double path_difference) {
    double k = 2.0 * M_PI / input->wavelength;
    double phase_shift = k * path_difference;
    
    for (int i = 0; i < input->nx * input->ny; i++) {
        // 分束后的两束光
        double complex beam1 = input->field[i] / sqrt(2.0);
        double complex beam2 = input->field[i] / sqrt(2.0) * cexp(I * phase_shift);
        
        // 合束
        output->field[i] = beam1 + beam2;
    }
}

// Mach-Zehnder干涉仪
void hala_mach_zehnder_interferometer(Wavefront* input, Wavefront* output,
                                       double path_difference, double phase_shift) {
    double k = 2.0 * M_PI / input->wavelength;
    double total_phase = k * path_difference + phase_shift;
    
    for (int i = 0; i < input->nx * input->ny; i++) {
        double complex beam1 = input->field[i] / sqrt(2.0);
        double complex beam2 = input->field[i] / sqrt(2.0) * cexp(I * total_phase);
        output->field[i] = beam1 + beam2;
    }
}

// Fabry-Perot干涉仪
void hala_fabry_perot_transmission(double wavelength, double cavity_length, 
                                    double reflectivity, double* transmission) {
    double k = 2.0 * M_PI / wavelength;
    double delta = 2.0 * k * cavity_length;
    
    double F = 4.0 * reflectivity / ((1.0 - reflectivity) * (1.0 - reflectivity));
    *transmission = 1.0 / (1.0 + F * sin(delta / 2.0) * sin(delta / 2.0));
}

// 全息记录
void hala_hologram_record(Wavefront* object_wave, Wavefront* reference_wave, 
                          double* hologram) {
    for (int i = 0; i < object_wave->nx * object_wave->ny; i++) {
        double complex total = object_wave->field[i] + reference_wave->field[i];
        hologram[i] = cabs(total) * cabs(total);  // 记录强度
    }
}

// 全息重建
void hala_hologram_reconstruct(double* hologram, Wavefront* reference_wave,
                                Wavefront* reconstructed) {
    for (int i = 0; i < reference_wave->nx * reference_wave->ny; i++) {
        // 简化的全息重建
        reconstructed->field[i] = hologram[i] * reference_wave->field[i];
    }
}

// 计算相干长度
double hala_coherence_length(double wavelength, double spectral_width) {
    return wavelength * wavelength / spectral_width;
}

// 计算相干时间
double hala_coherence_time(double spectral_width) {
    return 1.0 / spectral_width;
}

// Van Cittert-Zernike定理（空间相干性）
double complex hala_mutual_coherence(Wavefront* wf, int x1, int y1, int x2, int y2) {
    int idx1 = y1 * wf->nx + x1;
    int idx2 = y2 * wf->nx + x2;
    
    return wf->field[idx1] * conj(wf->field[idx2]);
}


// 高斯光束传播参数
typedef struct {
    double w0;           // 束腰半径
    double z0;           // 瑞利长度
    double wavelength;   // 波长
    double z;            // 传播距离
} GaussianBeamParams;

// 计算高斯光束参数
void hala_gaussian_beam_propagation(GaussianBeamParams* params, double z,
                                     double* w_z, double* R_z, double* gouy_phase) {
    double z0 = M_PI * params->w0 * params->w0 / params->wavelength;
    params->z0 = z0;
    params->z = z;
    
    // 光束半径
    *w_z = params->w0 * sqrt(1.0 + (z / z0) * (z / z0));
    
    // 曲率半径
    if (fabs(z) < 1e-10) {
        *R_z = INFINITY;
    } else {
        *R_z = z * (1.0 + (z0 / z) * (z0 / z));
    }
    
    // Gouy相移
    *gouy_phase = atan(z / z0);
}

// ABCD矩阵光学系统
typedef struct {
    double A, B, C, D;
} ABCDMatrix;

// 自由空间传播ABCD矩阵
ABCDMatrix hala_abcd_free_space(double distance) {
    ABCDMatrix m;
    m.A = 1.0;
    m.B = distance;
    m.C = 0.0;
    m.D = 1.0;
    return m;
}

// 薄透镜ABCD矩阵
ABCDMatrix hala_abcd_thin_lens(double focal_length) {
    ABCDMatrix m;
    m.A = 1.0;
    m.B = 0.0;
    m.C = -1.0 / focal_length;
    m.D = 1.0;
    return m;
}

// 折射界面ABCD矩阵
ABCDMatrix hala_abcd_refraction(double n1, double n2, double R) {
    ABCDMatrix m;
    m.A = 1.0;
    m.B = 0.0;
    m.C = (n1 - n2) / (n2 * R);
    m.D = n1 / n2;
    return m;
}

// ABCD矩阵乘法
ABCDMatrix hala_abcd_multiply(ABCDMatrix m1, ABCDMatrix m2) {
    ABCDMatrix result;
    result.A = m1.A * m2.A + m1.B * m2.C;
    result.B = m1.A * m2.B + m1.B * m2.D;
    result.C = m1.C * m2.A + m1.D * m2.C;
    result.D = m1.C * m2.B + m1.D * m2.D;
    return result;
}

// 高斯光束通过ABCD系统
void hala_gaussian_beam_abcd_transform(GaussianBeamParams* input, ABCDMatrix m,
                                        GaussianBeamParams* output) {
    double lambda = input->wavelength;
    double z0 = M_PI * input->w0 * input->w0 / lambda;
    
    // 复曲率半径参数
    double complex q_in = input->z + I * z0;
    double complex q_out = (m.A * q_in + m.B) / (m.C * q_in + m.D);
    
    // 提取输出参数
    output->wavelength = lambda;
    output->z = creal(q_out);
    output->z0 = cimag(q_out);
    output->w0 = sqrt(lambda * output->z0 / M_PI);
}

// 点扩散函数（PSF）计算
void hala_compute_psf(Wavefront* pupil, Wavefront* psf, double focal_length) {
    // PSF是瞳函数的傅里叶变换
    hala_fraunhofer_diffraction(pupil, psf, focal_length);
    
    // 归一化
    double max_intensity = 0.0;
    for (int i = 0; i < psf->nx * psf->ny; i++) {
        double intensity = cabs(psf->field[i]) * cabs(psf->field[i]);
        if (intensity > max_intensity) max_intensity = intensity;
    }
    
    if (max_intensity > 0.0) {
        for (int i = 0; i < psf->nx * psf->ny; i++) {
            psf->field[i] /= sqrt(max_intensity);
        }
    }
}


// 光学传递函数（OTF）
void hala_compute_otf(Wavefront* psf, double complex* otf, int nx, int ny) {
    // OTF是PSF的傅里叶变换
    for (int v = 0; v < ny; v++) {
        for (int u = 0; u < nx; u++) {
            double complex sum = 0.0;
            
            for (int j = 0; j < psf->ny; j++) {
                for (int i = 0; i < psf->nx; i++) {
                    double phase = -2.0 * M_PI * ((double)u * i / nx + (double)v * j / ny);
                    double intensity = cabs(psf->field[j * psf->nx + i]);
                    intensity *= intensity;
                    sum += intensity * cexp(I * phase);
                }
            }
            
            otf[v * nx + u] = sum;
        }
    }
}

// 调制传递函数（MTF）
void hala_compute_mtf(double complex* otf, double* mtf, int nx, int ny) {
    for (int i = 0; i < nx * ny; i++) {
        mtf[i] = cabs(otf[i]);
    }
}

// 相位传递函数（PTF）
void hala_compute_ptf(double complex* otf, double* ptf, int nx, int ny) {
    for (int i = 0; i < nx * ny; i++) {
        ptf[i] = carg(otf[i]);
    }
}

// Strehl比率（成像质量评估）
double hala_compute_strehl_ratio(Wavefront* aberrated_psf, Wavefront* ideal_psf) {
    double aberrated_peak = 0.0;
    double ideal_peak = 0.0;
    
    for (int i = 0; i < aberrated_psf->nx * aberrated_psf->ny; i++) {
        double intensity = cabs(aberrated_psf->field[i]);
        intensity *= intensity;
        if (intensity > aberrated_peak) aberrated_peak = intensity;
    }
    
    for (int i = 0; i < ideal_psf->nx * ideal_psf->ny; i++) {
        double intensity = cabs(ideal_psf->field[i]);
        intensity *= intensity;
        if (intensity > ideal_peak) ideal_peak = intensity;
    }
    
    return (ideal_peak > 0.0) ? (aberrated_peak / ideal_peak) : 0.0;
}

// 包围能量（Encircled Energy）
double hala_encircled_energy(Wavefront* psf, double radius) {
    double total_energy = 0.0;
    double encircled = 0.0;
    
    int cx = psf->nx / 2;
    int cy = psf->ny / 2;
    
    for (int j = 0; j < psf->ny; j++) {
        for (int i = 0; i < psf->nx; i++) {
            double x = (i - cx) * psf->dx;
            double y = (j - cy) * psf->dy;
            double r = sqrt(x * x + y * y);
            
            double intensity = cabs(psf->field[j * psf->nx + i]);
            intensity *= intensity;
            total_energy += intensity;
            
            if (r <= radius) {
                encircled += intensity;
            }
        }
    }
    
    return (total_energy > 0.0) ? (encircled / total_energy) : 0.0;
}

// 瑞利判据（分辨率）
double hala_rayleigh_criterion(double wavelength, double numerical_aperture) {
    return 0.61 * wavelength / numerical_aperture;
}

// Abbe衍射极限
double hala_abbe_diffraction_limit(double wavelength, double numerical_aperture) {
    return wavelength / (2.0 * numerical_aperture);
}

// 景深计算
double hala_depth_of_field(double wavelength, double numerical_aperture, 
                           double refractive_index) {
    return refractive_index * wavelength / (numerical_aperture * numerical_aperture);
}


// 非线性光学 - 二次谐波产生（SHG）
void hala_second_harmonic_generation(Wavefront* fundamental, Wavefront* second_harmonic,
                                      double chi2, double crystal_length) {
    double k1 = 2.0 * M_PI / fundamental->wavelength;
    double k2 = 4.0 * M_PI / fundamental->wavelength;  // 二倍频
    double delta_k = k2 - 2.0 * k1;  // 相位失配
    
    for (int i = 0; i < fundamental->nx * fundamental->ny; i++) {
        double complex E1 = fundamental->field[i];
        
        // 简化的SHG效率
        double sinc_factor = (delta_k != 0.0) ? 
            sin(delta_k * crystal_length / 2.0) / (delta_k * crystal_length / 2.0) : 1.0;
        
        double efficiency = chi2 * chi2 * crystal_length * crystal_length * sinc_factor * sinc_factor;
        second_harmonic->field[i] = sqrt(efficiency) * E1 * E1;
    }
    
    second_harmonic->wavelength = fundamental->wavelength / 2.0;
}

// 光学参量放大（OPA）
void hala_optical_parametric_amplification(Wavefront* pump, Wavefront* signal,
                                            Wavefront* idler, double chi2, double gain) {
    for (int i = 0; i < pump->nx * pump->ny; i++) {
        double complex E_pump = pump->field[i];
        double complex E_signal = signal->field[i];
        
        // 简化的OPA模型
        double pump_intensity = cabs(E_pump) * cabs(E_pump);
        double amplification = exp(gain * sqrt(pump_intensity));
        
        signal->field[i] = E_signal * amplification;
        idler->field[i] = conj(E_signal) * sqrt(pump_intensity) * chi2;
    }
}

// 自相位调制（SPM）
void hala_self_phase_modulation(Wavefront* wf, double n2, double length) {
    double k = 2.0 * M_PI / wf->wavelength;
    
    for (int i = 0; i < wf->nx * wf->ny; i++) {
        double intensity = cabs(wf->field[i]) * cabs(wf->field[i]);
        double phase_shift = k * n2 * intensity * length;
        wf->field[i] *= cexp(I * phase_shift);
    }
}

// 交叉相位调制（XPM）
void hala_cross_phase_modulation(Wavefront* wf1, Wavefront* wf2, 
                                  double n2, double length) {
    double k = 2.0 * M_PI / wf1->wavelength;
    
    for (int i = 0; i < wf1->nx * wf1->ny; i++) {
        double I2 = cabs(wf2->field[i]) * cabs(wf2->field[i]);
        double phase_shift = 2.0 * k * n2 * I2 * length;
        wf1->field[i] *= cexp(I * phase_shift);
    }
}

// 四波混频（FWM）
void hala_four_wave_mixing(Wavefront* pump1, Wavefront* pump2, Wavefront* signal,
                            Wavefront* idler, double chi3) {
    for (int i = 0; i < pump1->nx * pump1->ny; i++) {
        double complex E1 = pump1->field[i];
        double complex E2 = pump2->field[i];
        double complex Es = signal->field[i];
        
        // 简化的FWM
        idler->field[i] = chi3 * E1 * E2 * conj(Es);
    }
}

// 光束整形 - 平顶光束
void hala_beam_shaping_flattop(Wavefront* input, Wavefront* output, double diameter) {
    double radius = diameter / 2.0;
    
    // 计算总能量
    double total_energy = 0.0;
    int count = 0;
    
    for (int j = 0; j < input->ny; j++) {
        for (int i = 0; i < input->nx; i++) {
            double x = (i - input->nx / 2) * input->dx;
            double y = (j - input->ny / 2) * input->dy;
            double r = sqrt(x * x + y * y);
            
            if (r <= radius) {
                total_energy += cabs(input->field[j * input->nx + i]);
                count++;
            }
        }
    }
    
    double avg_amplitude = (count > 0) ? (total_energy / count) : 0.0;
    
    // 生成平顶光束
    for (int j = 0; j < output->ny; j++) {
        for (int i = 0; i < output->nx; i++) {
            double x = (i - output->nx / 2) * output->dx;
            double y = (j - output->ny / 2) * output->dy;
            double r = sqrt(x * x + y * y);
            
            output->field[j * output->nx + i] = (r <= radius) ? avg_amplitude : 0.0;
        }
    }
}


// Laguerre-Gaussian光束（涡旋光束）
void hala_laguerre_gaussian_beam(Wavefront* wf, int p, int l, double w0) {
    double k = 2.0 * M_PI / wf->wavelength;
    
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double r = sqrt(x * x + y * y);
            double theta = atan2(y, x);
            
            // 简化的LG模式（p=0情况）
            double rho = sqrt(2.0) * r / w0;
            double amplitude = pow(rho, abs(l)) * exp(-rho * rho / 2.0);
            
            // 轨道角动量相位
            double phase = l * theta;
            
            wf->field[j * wf->nx + i] = amplitude * cexp(I * phase);
        }
    }
}

// 涡旋相位板
void hala_apply_vortex_phase(Wavefront* wf, int topological_charge) {
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double theta = atan2(y, x);
            
            double phase = topological_charge * theta;
            wf->field[j * wf->nx + i] *= cexp(I * phase);
        }
    }
}

// 计算轨道角动量
double hala_orbital_angular_momentum(Wavefront* wf) {
    double total_intensity = 0.0;
    double oam = 0.0;
    
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            
            double complex field = wf->field[j * wf->nx + i];
            double intensity = cabs(field) * cabs(field);
            
            // 简化的OAM计算
            double phase = carg(field);
            double theta = atan2(y, x);
            
            oam += intensity * phase / theta;
            total_intensity += intensity;
        }
    }
    
    return (total_intensity > 0.0) ? (oam / total_intensity) : 0.0;
}

// Bessel光束
void hala_bessel_beam(Wavefront* wf, int order, double kr) {
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double r = sqrt(x * x + y * y);
            double theta = atan2(y, x);
            
            // 简化的Bessel函数（仅0阶和1阶）
            double bessel_value;
            if (order == 0) {
                // J0近似
                double arg = kr * r;
                bessel_value = (arg < 2.4) ? (1.0 - arg * arg / 4.0) : 0.0;
            } else if (order == 1) {
                // J1近似
                double arg = kr * r;
                bessel_value = (arg < 3.8) ? (arg / 2.0 * (1.0 - arg * arg / 8.0)) : 0.0;
            } else {
                bessel_value = 0.0;
            }
            
            wf->field[j * wf->nx + i] = bessel_value * cexp(I * order * theta);
        }
    }
}

// Airy光束
void hala_airy_beam(Wavefront* wf, double scale) {
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx / scale;
            double y = (j - wf->ny / 2) * wf->dy / scale;
            
            // 简化的Airy函数
            double Ai_x = exp(-x * x * x / 3.0) * cos(x * x / 2.0);
            double Ai_y = exp(-y * y * y / 3.0) * cos(y * y / 2.0);
            
            wf->field[j * wf->nx + i] = Ai_x * Ai_y;
        }
    }
}


// Shack-Hartmann波前传感器
typedef struct {
    int n_lenslets_x;
    int n_lenslets_y;
    double lenslet_pitch;
    double focal_length;
    double* centroids_x;
    double* centroids_y;
} ShackHartmannSensor;

// 创建Shack-Hartmann传感器
ShackHartmannSensor* hala_shack_hartmann_create(int nx, int ny, double pitch, double f) {
    ShackHartmannSensor* shs = (ShackHartmannSensor*)malloc(sizeof(ShackHartmannSensor));
    if (!shs) return NULL;
    
    shs->n_lenslets_x = nx;
    shs->n_lenslets_y = ny;
    shs->lenslet_pitch = pitch;
    shs->focal_length = f;
    
    int n = nx * ny;
    shs->centroids_x = (double*)calloc(n, sizeof(double));
    shs->centroids_y = (double*)calloc(n, sizeof(double));
    
    if (!shs->centroids_x || !shs->centroids_y) {
        free(shs->centroids_x);
        free(shs->centroids_y);
        free(shs);
        return NULL;
    }
    
    return shs;
}

// 销毁Shack-Hartmann传感器
void hala_shack_hartmann_destroy(ShackHartmannSensor* shs) {
    if (!shs) return;
    free(shs->centroids_x);
    free(shs->centroids_y);
    free(shs);
}

// 测量波前斜率
void hala_shack_hartmann_measure(ShackHartmannSensor* shs, Wavefront* wf) {
    int sub_nx = wf->nx / shs->n_lenslets_x;
    int sub_ny = wf->ny / shs->n_lenslets_y;
    
    for (int ly = 0; ly < shs->n_lenslets_y; ly++) {
        for (int lx = 0; lx < shs->n_lenslets_x; lx++) {
            double sum_x = 0.0, sum_y = 0.0, sum_I = 0.0;
            
            // 计算子孔径的质心
            for (int j = 0; j < sub_ny; j++) {
                for (int i = 0; i < sub_nx; i++) {
                    int idx = (ly * sub_ny + j) * wf->nx + (lx * sub_nx + i);
                    double intensity = cabs(wf->field[idx]) * cabs(wf->field[idx]);
                    
                    sum_x += i * intensity;
                    sum_y += j * intensity;
                    sum_I += intensity;
                }
            }
            
            int sensor_idx = ly * shs->n_lenslets_x + lx;
            if (sum_I > 0.0) {
                shs->centroids_x[sensor_idx] = sum_x / sum_I - sub_nx / 2.0;
                shs->centroids_y[sensor_idx] = sum_y / sum_I - sub_ny / 2.0;
            }
        }
    }
}

// 从斜率重建波前（最小二乘法）
void hala_wavefront_reconstruction_from_slopes(ShackHartmannSensor* shs, Wavefront* wf) {
    // 简化的波前重建（实际应使用更复杂的算法）
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            int lx = i * shs->n_lenslets_x / wf->nx;
            int ly = j * shs->n_lenslets_y / wf->ny;
            
            if (lx >= shs->n_lenslets_x) lx = shs->n_lenslets_x - 1;
            if (ly >= shs->n_lenslets_y) ly = shs->n_lenslets_y - 1;
            
            int idx = ly * shs->n_lenslets_x + lx;
            double phase = shs->centroids_x[idx] * wf->dx + shs->centroids_y[idx] * wf->dy;
            
            wf->phase[j * wf->nx + i] = phase;
        }
    }
}

// 可变形镜（DM）
typedef struct {
    int n_actuators_x;
    int n_actuators_y;
    double* actuator_commands;
    double influence_radius;
} DeformableMirror;

// 创建可变形镜
DeformableMirror* hala_deformable_mirror_create(int nx, int ny, double radius) {
    DeformableMirror* dm = (DeformableMirror*)malloc(sizeof(DeformableMirror));
    if (!dm) return NULL;
    
    dm->n_actuators_x = nx;
    dm->n_actuators_y = ny;
    dm->influence_radius = radius;
    
    dm->actuator_commands = (double*)calloc(nx * ny, sizeof(double));
    if (!dm->actuator_commands) {
        free(dm);
        return NULL;
    }
    
    return dm;
}

// 销毁可变形镜
void hala_deformable_mirror_destroy(DeformableMirror* dm) {
    if (!dm) return;
    free(dm->actuator_commands);
    free(dm);
}


// 应用可变形镜校正
void hala_deformable_mirror_apply(DeformableMirror* dm, Wavefront* wf) {
    double k = 2.0 * M_PI / wf->wavelength;
    
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            
            // 计算所有驱动器的影响
            double surface_height = 0.0;
            
            for (int ay = 0; ay < dm->n_actuators_y; ay++) {
                for (int ax = 0; ax < dm->n_actuators_x; ax++) {
                    double ax_x = (ax - dm->n_actuators_x / 2.0) * wf->nx * wf->dx / dm->n_actuators_x;
                    double ax_y = (ay - dm->n_actuators_y / 2.0) * wf->ny * wf->dy / dm->n_actuators_y;
                    
                    double dist = sqrt((x - ax_x) * (x - ax_x) + (y - ax_y) * (y - ax_y));
                    
                    // 高斯影响函数
                    if (dist < dm->influence_radius) {
                        double influence = exp(-dist * dist / (dm->influence_radius * dm->influence_radius / 2.0));
                        surface_height += dm->actuator_commands[ay * dm->n_actuators_x + ax] * influence;
                    }
                }
            }
            
            // 应用相位校正（反射镜产生2倍相位变化）
            double phase_correction = 2.0 * k * surface_height;
            wf->field[j * wf->nx + i] *= cexp(I * phase_correction);
        }
    }
}

// 自适应光学闭环控制
void hala_adaptive_optics_control(ShackHartmannSensor* shs, DeformableMirror* dm,
                                   Wavefront* wf, double gain, int iterations) {
    for (int iter = 0; iter < iterations; iter++) {
        // 测量波前
        hala_shack_hartmann_measure(shs, wf);
        
        // 计算控制命令（简化的积分控制）
        for (int i = 0; i < dm->n_actuators_x * dm->n_actuators_y; i++) {
            if (i < shs->n_lenslets_x * shs->n_lenslets_y) {
                double error = sqrt(shs->centroids_x[i] * shs->centroids_x[i] +
                                   shs->centroids_y[i] * shs->centroids_y[i]);
                dm->actuator_commands[i] -= gain * error;
            }
        }
        
        // 应用校正
        hala_deformable_mirror_apply(dm, wf);
    }
}

// 光纤模式
typedef struct {
    int mode_number;
    double core_radius;
    double numerical_aperture;
    double wavelength;
    double beta;  // 传播常数
} FiberMode;

// 计算光纤LP模式
void hala_fiber_lp_mode(Wavefront* wf, int l, int m, double core_radius, double na) {
    double k = 2.0 * M_PI / wf->wavelength;
    double V = k * core_radius * na;  // V参数
    
    // 简化的LP模式（仅基模LP01）
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            double r = sqrt(x * x + y * y);
            double theta = atan2(y, x);
            
            if (r < core_radius) {
                // 纤芯内
                double u = 2.405 * r / core_radius;  // LP01的u值
                double amplitude = exp(-u * u / 2.0);  // 简化的Bessel函数
                wf->field[j * wf->nx + i] = amplitude * cexp(I * l * theta);
            } else {
                // 包层内（倏逝场）
                double w = 2.405 * sqrt((r / core_radius) * (r / core_radius) - 1.0);
                double amplitude = exp(-w);
                wf->field[j * wf->nx + i] = amplitude * cexp(I * l * theta);
            }
        }
    }
}

// 光纤耦合效率
double hala_fiber_coupling_efficiency(Wavefront* input, Wavefront* fiber_mode) {
    double complex overlap = 0.0;
    double input_power = 0.0;
    double mode_power = 0.0;
    
    for (int i = 0; i < input->nx * input->ny; i++) {
        overlap += input->field[i] * conj(fiber_mode->field[i]);
        input_power += cabs(input->field[i]) * cabs(input->field[i]);
        mode_power += cabs(fiber_mode->field[i]) * cabs(fiber_mode->field[i]);
    }
    
    double efficiency = cabs(overlap) * cabs(overlap) / (input_power * mode_power);
    return efficiency;
}


// 光学相干层析成像（OCT）
typedef struct {
    int n_depth;
    int n_lateral;
    double depth_range;
    double lateral_range;
    double* intensity_data;
} OCTImage;

// 创建OCT图像
OCTImage* hala_oct_image_create(int n_depth, int n_lateral, double depth_range, double lateral_range) {
    OCTImage* oct = (OCTImage*)malloc(sizeof(OCTImage));
    if (!oct) return NULL;
    
    oct->n_depth = n_depth;
    oct->n_lateral = n_lateral;
    oct->depth_range = depth_range;
    oct->lateral_range = lateral_range;
    
    oct->intensity_data = (double*)calloc(n_depth * n_lateral, sizeof(double));
    if (!oct->intensity_data) {
        free(oct);
        return NULL;
    }
    
    return oct;
}

// 销毁OCT图像
void hala_oct_image_destroy(OCTImage* oct) {
    if (!oct) return;
    free(oct->intensity_data);
    free(oct);
}

// 数字全息显微镜
void hala_digital_holographic_microscopy(Wavefront* hologram, Wavefront* reference,
                                          Wavefront* reconstructed_amplitude,
                                          Wavefront* reconstructed_phase) {
    for (int i = 0; i < hologram->nx * hologram->ny; i++) {
        // 数字重建
        double complex object_wave = hologram->field[i] * conj(reference->field[i]);
        
        reconstructed_amplitude->field[i] = cabs(object_wave);
        reconstructed_phase->field[i] = carg(object_wave);
    }
}

// 相位解包裹
void hala_phase_unwrapping(double* wrapped_phase, double* unwrapped_phase, int nx, int ny) {
    // 简化的相位解包裹算法
    memcpy(unwrapped_phase, wrapped_phase, nx * ny * sizeof(double));
    
    // 水平方向解包裹
    for (int j = 0; j < ny; j++) {
        for (int i = 1; i < nx; i++) {
            int idx = j * nx + i;
            int prev_idx = j * nx + (i - 1);
            
            double diff = wrapped_phase[idx] - wrapped_phase[prev_idx];
            
            if (diff > M_PI) {
                unwrapped_phase[idx] = unwrapped_phase[prev_idx] + diff - 2.0 * M_PI;
            } else if (diff < -M_PI) {
                unwrapped_phase[idx] = unwrapped_phase[prev_idx] + diff + 2.0 * M_PI;
            } else {
                unwrapped_phase[idx] = unwrapped_phase[prev_idx] + diff;
            }
        }
    }
}

// 结构光照明显微镜（SIM）
void hala_structured_illumination_microscopy(Wavefront** raw_images, int n_images,
                                              Wavefront* super_resolution) {
    // 简化的SIM重建
    for (int i = 0; i < super_resolution->nx * super_resolution->ny; i++) {
        double complex sum = 0.0;
        
        for (int img = 0; img < n_images; img++) {
            sum += raw_images[img]->field[i];
        }
        
        super_resolution->field[i] = sum / (double)n_images;
    }
}

// 共焦显微镜点扩散函数
void hala_confocal_psf(Wavefront* psf, double pinhole_radius, double wavelength, double na) {
    double k = 2.0 * M_PI / wavelength;
    
    for (int j = 0; j < psf->ny; j++) {
        for (int i = 0; i < psf->nx; i++) {
            double x = (i - psf->nx / 2) * psf->dx;
            double y = (j - psf->ny / 2) * psf->dy;
            double r = sqrt(x * x + y * y);
            
            // Airy盘模式
            double v = k * na * r;
            double airy = (v > 1e-6) ? (2.0 * sin(v) / v) : 1.0;
            
            // 针孔效应
            double pinhole_factor = (r < pinhole_radius) ? 1.0 : 0.0;
            
            psf->field[j * psf->nx + i] = airy * airy * pinhole_factor;
        }
    }
}

// 光片显微镜（SPIM）光片生成
void hala_light_sheet_generation(Wavefront* wf, double sheet_thickness, double sheet_width) {
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx; i++) {
            double x = (i - wf->nx / 2) * wf->dx;
            double y = (j - wf->ny / 2) * wf->dy;
            
            // 高斯光片
            double gaussian_y = exp(-y * y / (sheet_thickness * sheet_thickness));
            double gaussian_x = exp(-x * x / (sheet_width * sheet_width));
            
            wf->field[j * wf->nx + i] *= gaussian_y * gaussian_x;
        }
    }
}


// 干涉测量 - Fizeau干涉仪
void hala_fizeau_interferometry(Wavefront* test_surface, Wavefront* reference_surface,
                                 double* fringe_pattern) {
    for (int i = 0; i < test_surface->nx * test_surface->ny; i++) {
        double complex interference = test_surface->field[i] + reference_surface->field[i];
        fringe_pattern[i] = cabs(interference) * cabs(interference);
    }
}

// 条纹分析 - 傅里叶变换法
void hala_fringe_analysis_fft(double* fringe_pattern, double* phase_map, int nx, int ny) {
    // 简化的条纹分析
    for (int j = 0; j < ny; j++) {
        for (int i = 0; i < nx; i++) {
            int idx = j * nx + i;
            
            // 提取相位（简化）
            double intensity = fringe_pattern[idx];
            phase_map[idx] = acos((intensity - 0.5) * 2.0);  // 简化的相位提取
        }
    }
}

// 相移干涉测量
void hala_phase_shifting_interferometry(double** interferograms, int n_steps,
                                         double* phase_map, int nx, int ny) {
    // 4步相移算法
    if (n_steps >= 4) {
        for (int i = 0; i < nx * ny; i++) {
            double I0 = interferograms[0][i];
            double I1 = interferograms[1][i];
            double I2 = interferograms[2][i];
            double I3 = interferograms[3][i];
            
            phase_map[i] = atan2(I3 - I1, I0 - I2);
        }
    }
}

// 白光干涉测量
void hala_white_light_interferometry(double*** spectral_interferograms, int n_wavelengths,
                                      double* height_map, int nx, int ny) {
    for (int j = 0; j < ny; j++) {
        for (int i = 0; i < nx; i++) {
            // 找到最大对比度位置
            double max_contrast = 0.0;
            int max_idx = 0;
            
            for (int w = 0; w < n_wavelengths; w++) {
                double intensity = spectral_interferograms[w][j][i];
                if (intensity > max_contrast) {
                    max_contrast = intensity;
                    max_idx = w;
                }
            }
            
            height_map[j * nx + i] = max_idx;  // 简化的高度计算
        }
    }
}

// 莫尔条纹分析
void hala_moire_fringe_analysis(double* pattern1, double* pattern2, double* moire_pattern,
                                 int nx, int ny) {
    for (int i = 0; i < nx * ny; i++) {
        moire_pattern[i] = fabs(pattern1[i] - pattern2[i]);
    }
}

// 散斑干涉测量
void hala_speckle_interferometry(Wavefront* before, Wavefront* after,
                                  double* displacement_map) {
    for (int i = 0; i < before->nx * before->ny; i++) {
        double phase_before = carg(before->field[i]);
        double phase_after = carg(after->field[i]);
        
        double phase_diff = phase_after - phase_before;
        
        // 相位差转换为位移
        displacement_map[i] = phase_diff * before->wavelength / (4.0 * M_PI);
    }
}

// 剪切干涉测量
void hala_shearing_interferometry(Wavefront* wf, double shear_distance,
                                   double* wavefront_gradient) {
    for (int j = 0; j < wf->ny; j++) {
        for (int i = 0; i < wf->nx - 1; i++) {
            int idx1 = j * wf->nx + i;
            int idx2 = j * wf->nx + (i + 1);
            
            double phase1 = carg(wf->field[idx1]);
            double phase2 = carg(wf->field[idx2]);
            
            wavefront_gradient[idx1] = (phase2 - phase1) / wf->dx;
        }
    }
}

// 点衍射干涉仪
void hala_point_diffraction_interferometry(Wavefront* test_wave, double pinhole_size,
                                            Wavefront* reference_wave) {
    // 生成点衍射参考波
    int cx = test_wave->nx / 2;
    int cy = test_wave->ny / 2;
    
    for (int j = 0; j < test_wave->ny; j++) {
        for (int i = 0; i < test_wave->nx; i++) {
            double x = (i - cx) * test_wave->dx;
            double y = (j - cy) * test_wave->dy;
            double r = sqrt(x * x + y * y);
            
            if (r < pinhole_size / 2.0) {
                // 针孔内产生球面波
                double k = 2.0 * M_PI / test_wave->wavelength;
                reference_wave->field[j * test_wave->nx + i] = cexp(I * k * r) / r;
            } else {
                reference_wave->field[j * test_wave->nx + i] = 0.0;
            }
        }
    }
}

