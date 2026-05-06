/*
 * hala_circuit.h — HaLa Circuit Simulator Public API
 *
 * SPICE-like circuit simulator using Modified Nodal Analysis (MNA).
 * Supports DC operating point, transient, and AC small-signal analysis.
 *
 * Part of HaLa, a scientific computing platform.
 */

#ifndef HALA_CIRCUIT_H
#define HALA_CIRCUIT_H

#include <stdlib.h>

#include "hala_circuit_schematic.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Component type enumeration                                        */
/* ------------------------------------------------------------------ */
typedef enum {
    HALA_COMP_RESISTOR,
    HALA_COMP_CAPACITOR,
    HALA_COMP_INDUCTOR,
    HALA_COMP_VSOURCE,
    HALA_COMP_ISOURCE,
    HALA_COMP_DIODE
} HalaComponentType;

/* ------------------------------------------------------------------ */
/*  Component descriptor                                              */
/* ------------------------------------------------------------------ */
typedef struct {
    HalaComponentType type;
    int node_pos;           /* positive / anode node   */
    int node_neg;           /* negative / cathode node */
    double value;           /* R, C, L, V, or I        */
    double aux;             /* diode: saturation current Is */
    double aux2;            /* diode: thermal voltage Vt    */
} HalaComponent;

/* ------------------------------------------------------------------ */
/*  Circuit container                                                 */
/* ------------------------------------------------------------------ */
typedef struct {
    HalaComponent *components;
    int num_components;
    int max_components;
    int num_nodes;          /* highest node index (0 = ground) */
    int max_nodes;
    int num_vsources;       /* count of voltage sources (MNA extra rows) */
} HalaCircuit;

/* ------------------------------------------------------------------ */
/*  MNA linear system  (size = num_nodes + num_vsources)              */
/* ------------------------------------------------------------------ */
typedef struct {
    double *G;              /* conductance matrix  (n x n, row-major) */
    double *I;              /* RHS current vector  (n)                */
    double *V;              /* solution vector     (n)                */
    int     n;              /* system dimension                       */
} HalaMNASystem;

/* ------------------------------------------------------------------ */
/*  Public API                                                        */
/* ------------------------------------------------------------------ */

/* Lifecycle */
HalaCircuit *hala_circuit_create(int max_nodes, int max_components);
void         hala_circuit_destroy(HalaCircuit *circuit);

/* Netlist construction */
int hala_circuit_add_resistor(HalaCircuit *circuit, int n1, int n2, double R);
int hala_circuit_add_capacitor(HalaCircuit *circuit, int n1, int n2, double C);
int hala_circuit_add_inductor(HalaCircuit *circuit, int n1, int n2, double L);
int hala_circuit_add_vsource(HalaCircuit *circuit, int n_pos, int n_neg, double V);
int hala_circuit_add_isource(HalaCircuit *circuit, int n_pos, int n_neg, double I);
int hala_circuit_add_diode(HalaCircuit *circuit, int n_anode, int n_cathode,
                           double Is, double Vt);

/* Analysis */
int hala_circuit_dc_solve(HalaCircuit *circuit, double *voltages_out);
int hala_circuit_transient(HalaCircuit *circuit, double dt, int steps,
                           int node, double *output);
int hala_circuit_ac_analysis(HalaCircuit *circuit, double freq,
                             double *mag_out, double *phase_out);

#ifdef __cplusplus
}
#endif

#endif /* HALA_CIRCUIT_H */
