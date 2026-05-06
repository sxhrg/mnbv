// HaLa 射频模块 - 头文件
// 文档编号：HaLa-PLAN-18

#ifndef HALA_RF_H
#define HALA_RF_H

#include "../include/hala.h"
#include "../include/hala_complex.h"

#ifdef __cplusplus
extern "C" {
#endif

// S参数网络
typedef struct SParameterNetwork SParameterNetwork;

SParameterNetwork* hala_sparam_create(int n_ports, int n_freq);
void hala_sparam_destroy(SParameterNetwork *net);
void hala_sparam_set_frequency(SParameterNetwork *net, int idx, double freq);
void hala_sparam_set(SParameterNetwork *net, int freq_idx, int port_i, int port_j,
                     double complex value);
double complex hala_sparam_get(SParameterNetwork *net, int freq_idx,
                               int port_i, int port_j);
double hala_sparam_return_loss(SParameterNetwork *net, int freq_idx, int port);
double hala_sparam_insertion_loss(SParameterNetwork *net, int freq_idx,
                                  int port_i, int port_j);
double hala_sparam_vswr(SParameterNetwork *net, int freq_idx, int port);
void hala_sparam_to_z(SParameterNetwork *net, int freq_idx, double complex *Z);
void hala_sparam_to_y(SParameterNetwork *net, int freq_idx, double complex *Y);
void hala_sparam_cascade(SParameterNetwork *net1, SParameterNetwork *net2,
                         SParameterNetwork *result, int freq_idx);
double hala_sparam_group_delay(SParameterNetwork *net, int freq_idx, int port_i, int port_j);
double hala_sparam_stability_k(SParameterNetwork *net, int freq_idx);

// 传输线
typedef struct TransmissionLine TransmissionLine;

TransmissionLine* hala_tline_create(const char *type, double Z0, double length);
void hala_tline_destroy(TransmissionLine *tline);
void hala_tline_update_propagation(TransmissionLine *tline, double freq);
double hala_tline_microstrip_z0(double w, double h, double eps_r);
double hala_tline_coax_z0(double D, double d, double eps_r);
double hala_tline_stripline_z0(double w, double b, double eps_r);
double complex hala_tline_reflection_coef(double complex ZL, double Z0);
double complex hala_tline_input_impedance(TransmissionLine *tline, double complex ZL);
double hala_tline_quarter_wave_transformer(double ZL, double Z0);
void hala_tline_smith_normalize(double complex Z, double Z0, double *r, double *x);
double complex hala_tline_smith_denormalize(double r, double x, double Z0);
double hala_tline_vswr(double complex Gamma);
double hala_tline_return_loss(double complex Gamma);
double hala_tline_mismatch_loss(double complex Gamma);

// 阻抗匹配
typedef struct StubMatch StubMatch;
typedef struct DoubleStubMatch DoubleStubMatch;

int hala_tline_single_stub_match(double complex ZL, double Z0,
                                  double beta, StubMatch *match);
int hala_tline_double_stub_match(double complex ZL, double Z0,
                                  double spacing, double beta,
                                  DoubleStubMatch *match);

// 天线
typedef struct Antenna Antenna;

Antenna* hala_antenna_create(const char *type, double freq,
                              int n_theta, int n_phi);
void hala_antenna_destroy(Antenna *ant);
void hala_antenna_set_field(Antenna *ant, int i_theta, int i_phi,
                             double complex E_theta, double complex E_phi);
double hala_antenna_radiation_intensity(Antenna *ant, int i_theta, int i_phi);
double hala_antenna_radiated_power(Antenna *ant);
double hala_antenna_directivity(Antenna *ant);
double hala_antenna_gain(Antenna *ant);
double hala_antenna_hpbw(Antenna *ant, int phi_idx);
void hala_antenna_dipole_pattern(Antenna *ant, double length);
void hala_antenna_patch_pattern(Antenna *ant, double W, double L);
void hala_antenna_array_pattern(Antenna *ant, int N, double d,
                                 double *weights, double *phases);
double hala_antenna_front_to_back_ratio(Antenna *ant);
double hala_antenna_effective_aperture(Antenna *ant);
void hala_antenna_normalize_pattern(Antenna *ant);

#ifdef __cplusplus
}
#endif

#endif // HALA_RF_H
