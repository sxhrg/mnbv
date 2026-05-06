/**
 * hala_circuit_advanced.h - Advanced circuit simulation API
 *
 * Extended circuit analysis capabilities including:
 * - Modified Nodal Analysis (MNA)
 * - SPICE-compatible device models
 * - DC, AC, and transient analysis
 * - Nonlinear solver (Newton-Raphson)
 * - Netlist parser
 */

#ifndef HALA_CIRCUIT_ADVANCED_H
#define HALA_CIRCUIT_ADVANCED_H

#include "hala_circuit.h"
#include "hala_sparse.h"
#include "hala_ode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── MNA System ──────────────────────────────────────────────────── */

typedef struct hala_mna_system_t hala_mna_system_t;

HALA_EXPORT hala_mna_system_t* hala_mna_create(int64_t num_nodes, int64_t num_vsources);
HALA_EXPORT void hala_mna_destroy(hala_mna_system_t* sys);
HALA_EXPORT int hala_mna_stamp_resistor(hala_mna_system_t* sys, int n1, int n2, double R);
HALA_EXPORT int hala_mna_stamp_capacitor(hala_mna_system_t* sys, int n1, int n2, double C, double dt);
HALA_EXPORT int hala_mna_stamp_inductor(hala_mna_system_t* sys, int n1, int n2, double L, double dt);
HALA_EXPORT int hala_mna_stamp_vsource(hala_mna_system_t* sys, int n1, int n2, double V, int vsrc_idx);
HALA_EXPORT int hala_mna_stamp_isource(hala_mna_system_t* sys, int n1, int n2, double I_val);
HALA_EXPORT int hala_mna_solve(hala_mna_system_t* sys);
HALA_EXPORT int hala_mna_build_matrix(HalaCircuit* circuit, hala_mna_system_t* sys);

/* ── Device Models ───────────────────────────────────────────────── */

typedef struct {
    double Is;
    double Vt;
    double n;
} hala_diode_model_t;

typedef struct {
    double Is;
    double Bf;
    double Br;
    double Vaf;
    double Var;
} hala_bjt_model_t;

typedef struct {
    double Vto;
    double Kp;
    double lambda;
    double W;
    double L;
} hala_mosfet_model_t;

HALA_EXPORT void hala_diode_eval(const hala_diode_model_t* model, double V, double* I, double* G);
HALA_EXPORT void hala_bjt_eval_npn(const hala_bjt_model_t* model, double Vbe, double Vbc,
                                   double* Ib, double* Ic, double* Ie,
                                   double* gbe, double* gbc, double* gce);
HALA_EXPORT void hala_mosfet_eval_nmos(const hala_mosfet_model_t* model, double Vgs, double Vds,
                                       double* Id, double* gm, double* gds);

/* ── DC Analysis ─────────────────────────────────────────────────── */

HALA_EXPORT int hala_dc_solve_newton(HalaCircuit* circuit, double* V_out);

/* ── AC Analysis ─────────────────────────────────────────────────── */

typedef struct {
    double* freq;
    double* mag;
    double* phase;
    int n_points;
    int node;
} hala_ac_result_t;

HALA_EXPORT hala_ac_result_t* hala_ac_sweep(HalaCircuit* circuit, double* V_dc,
                                            double f_start, double f_stop, int n_points,
                                            int output_node);
HALA_EXPORT void hala_ac_result_free(hala_ac_result_t* result);

/* ── Transient Analysis ──────────────────────────────────────────── */

typedef struct {
    double* t;
    double** V;
    int n_nodes;
    int n_steps;
} hala_transient_result_t;

HALA_EXPORT hala_transient_result_t* hala_transient_solve(HalaCircuit* circuit, double t_start,
                                                          double t_stop, double dt);
HALA_EXPORT hala_transient_result_t* hala_transient_adaptive(HalaCircuit* circuit, double t_start,
                                                             double t_stop, double rtol, double atol);
HALA_EXPORT void hala_transient_result_free(hala_transient_result_t* result);

/* ── Netlist Parser ──────────────────────────────────────────────── */

HALA_EXPORT HalaCircuit* hala_netlist_parse_file(const char* filename);
HALA_EXPORT HalaCircuit* hala_netlist_parse_string(const char* netlist);
HALA_EXPORT int hala_netlist_export(HalaCircuit* circuit, const char* filename);

#ifdef __cplusplus
}
#endif

#endif /* HALA_CIRCUIT_ADVANCED_H */
