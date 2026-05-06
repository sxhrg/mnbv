/**
 * hala_power.h - Power system analysis API
 *
 * Comprehensive power system analysis including:
 * - Power flow (load flow) analysis
 * - Short circuit analysis
 * - Harmonic analysis
 * - Motor models (induction, synchronous, DC)
 * - Stability analysis
 */

#ifndef HALA_POWER_H
#define HALA_POWER_H

#include <complex.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Power Flow Analysis ─────────────────────────────────────────── */

typedef enum {
    BUS_SLACK,
    BUS_PV,
    BUS_PQ
} hala_bus_type_t;

typedef struct {
    int id;
    hala_bus_type_t type;
    double V_mag;
    double V_angle;
    double P_gen;
    double Q_gen;
    double P_load;
    double Q_load;
    double V_min;
    double V_max;
    double Q_min;
    double Q_max;
} hala_bus_t;

typedef struct {
    int from_bus;
    int to_bus;
    double R;
    double X;
    double B;
    double tap_ratio;
    double phase_shift;
    int status;
} hala_branch_t;

typedef struct {
    hala_bus_t* buses;
    hala_branch_t* branches;
    int n_buses;
    int n_branches;
    double base_MVA;
} hala_power_system_t;

typedef struct {
    double* V_mag;
    double* V_angle;
    double* P;
    double* Q;
    int n_iter;
    int converged;
} hala_power_flow_result_t;

HALA_EXPORT hala_power_system_t* hala_power_system_create(int n_buses, int n_branches);
HALA_EXPORT void hala_power_system_destroy(hala_power_system_t* sys);
HALA_EXPORT hala_power_flow_result_t* hala_power_flow_solve(hala_power_system_t* sys, double tol, int max_iter);
HALA_EXPORT void hala_power_flow_result_free(hala_power_flow_result_t* result);

/* ── Short Circuit Analysis ──────────────────────────────────────── */

typedef enum {
    FAULT_3PHASE,
    FAULT_LINE_TO_GROUND,
    FAULT_LINE_TO_LINE,
    FAULT_DOUBLE_LG
} hala_fault_type_t;

typedef struct {
    double complex* Z_pos;
    double complex* Z_neg;
    double complex* Z_zero;
    int n;
} hala_sequence_networks_t;

typedef struct {
    hala_fault_type_t type;
    int fault_bus;
    double complex I_fault[3];
    double complex* V_bus;
    double I_mag;
    int n_buses;
} hala_short_circuit_result_t;

HALA_EXPORT hala_sequence_networks_t* hala_sequence_networks_create(int n);
HALA_EXPORT void hala_sequence_networks_destroy(hala_sequence_networks_t* seq);
HALA_EXPORT hala_short_circuit_result_t* hala_fault_3phase(hala_sequence_networks_t* seq,
                                                           int fault_bus, double V_prefault);
HALA_EXPORT hala_short_circuit_result_t* hala_fault_slg(hala_sequence_networks_t* seq,
                                                        int fault_bus, double V_prefault);
HALA_EXPORT hala_short_circuit_result_t* hala_fault_ll(hala_sequence_networks_t* seq,
                                                       int fault_bus, double V_prefault);
HALA_EXPORT double hala_fault_mva(hala_short_circuit_result_t* result, double base_MVA, double base_kV);
HALA_EXPORT void hala_short_circuit_result_free(hala_short_circuit_result_t* result);

/* ── Harmonic Analysis ───────────────────────────────────────────── */

typedef struct {
    int n_harmonics;
    double* frequencies;
    double* magnitudes;
    double* phases;
    double THD;
    double fundamental;
} hala_harmonic_spectrum_t;

typedef struct {
    int bus;
    int harmonic_order;
    double magnitude;
    double phase;
} hala_harmonic_source_t;

typedef struct {
    hala_harmonic_spectrum_t** bus_voltages;
    hala_harmonic_spectrum_t** branch_currents;
    int n_buses;
    int n_branches;
} hala_harmonic_analysis_result_t;

typedef struct {
    double* frequencies;
    double* impedances;
    int n_resonances;
} hala_resonance_result_t;

HALA_EXPORT hala_harmonic_spectrum_t* hala_harmonic_spectrum_create(int n_harmonics);
HALA_EXPORT void hala_harmonic_spectrum_destroy(hala_harmonic_spectrum_t* spec);
HALA_EXPORT double hala_calculate_thd(hala_harmonic_spectrum_t* spec);
HALA_EXPORT hala_harmonic_analysis_result_t* hala_harmonic_analysis_solve(
    double complex* Y_fundamental, hala_harmonic_source_t* sources, int n_sources,
    int n_buses, int n_branches, int max_harmonic, double fundamental_freq);
HALA_EXPORT void hala_harmonic_analysis_result_destroy(hala_harmonic_analysis_result_t* result);
HALA_EXPORT hala_resonance_result_t* hala_find_resonances(double complex* Y_bus, int bus, int n_buses,
                                                          double fundamental_freq, int max_harmonic);
HALA_EXPORT void hala_resonance_result_free(hala_resonance_result_t* result);

/* ── Motor Models ────────────────────────────────────────────────── */

typedef struct {
    double P;
    double Rs;
    double Rr;
    double Xs;
    double Xr;
    double Xm;
    double J;
    double rated_power;
    double rated_voltage;
    double rated_freq;
} hala_induction_motor_t;

typedef struct {
    double P;
    double Rs;
    double Ld;
    double Lq;
    double lambda_m;
    double J;
    double B;
} hala_pmsm_motor_t;

typedef struct {
    double Ra;
    double La;
    double Ke;
    double Kt;
    double J;
    double B;
} hala_dc_motor_t;

typedef struct {
    double* time;
    double* speed;
    double* torque;
    double* current;
    int n_points;
} hala_motor_starting_result_t;

HALA_EXPORT hala_induction_motor_t* hala_induction_motor_create(double rated_power, double rated_voltage,
                                                                double rated_freq, int poles);
HALA_EXPORT void hala_induction_motor_destroy(hala_induction_motor_t* motor);
HALA_EXPORT double hala_motor_sync_speed(hala_induction_motor_t* motor, double freq);
HALA_EXPORT double hala_induction_motor_torque(hala_induction_motor_t* motor, double slip,
                                               double voltage, double freq);
HALA_EXPORT double complex hala_induction_motor_current(hala_induction_motor_t* motor, double slip,
                                                        double voltage, double freq);
HALA_EXPORT double hala_pmsm_torque(hala_pmsm_motor_t* motor, double id, double iq);
HALA_EXPORT hala_motor_starting_result_t* hala_motor_starting_analysis(hala_induction_motor_t* motor,
                                                                       double voltage, double freq,
                                                                       double t_end, double dt);
HALA_EXPORT void hala_motor_starting_result_free(hala_motor_starting_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_POWER_H */
