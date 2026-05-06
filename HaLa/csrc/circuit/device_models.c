/**
 * device_models.c - SPICE-compatible device models
 *
 * Implements standard circuit elements: R, L, C, diodes, BJT, MOSFET.
 * Provides nonlinear device evaluation and Jacobian computation.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../include/hala_circuit.h"

#define VT_DEFAULT 0.026  /* Thermal voltage at 300K */
#define GMIN 1e-12        /* Minimum conductance for numerical stability */

/* Diode model: I = Is*(exp(V/Vt) - 1) */
typedef struct {
    double Is;  /* Saturation current */
    double Vt;  /* Thermal voltage */
    double n;   /* Ideality factor */
} hala_diode_model_t;

/* Evaluate diode current and conductance */
void hala_diode_eval(const hala_diode_model_t* model, double V, double* I, double* G) {
    double Vd = V / (model->n * model->Vt);

    if (Vd > 80.0) {
        /* Linear extrapolation to avoid overflow */
        double exp_80 = exp(80.0);
        *I = model->Is * (exp_80 * (1.0 + Vd - 80.0) - 1.0);
        *G = model->Is * exp_80 / (model->n * model->Vt);
    } else if (Vd < -80.0) {
        *I = -model->Is;
        *G = GMIN;
    } else {
        double exp_Vd = exp(Vd);
        *I = model->Is * (exp_Vd - 1.0);
        *G = model->Is * exp_Vd / (model->n * model->Vt);
    }

    /* Add GMIN for numerical stability */
    *G += GMIN;
}

/* BJT Ebers-Moll model */
typedef struct {
    double Is;      /* Saturation current */
    double Bf;      /* Forward beta */
    double Br;      /* Reverse beta */
    double Vaf;     /* Forward Early voltage */
    double Var;     /* Reverse Early voltage */
} hala_bjt_model_t;

void hala_bjt_eval_npn(const hala_bjt_model_t* model, double Vbe, double Vbc,
                       double* Ib, double* Ic, double* Ie,
                       double* gbe, double* gbc, double* gce) {
    double Vt = VT_DEFAULT;

    /* Forward and reverse currents */
    double If = model->Is * (exp(Vbe / Vt) - 1.0);
    double Ir = model->Is * (exp(Vbc / Vt) - 1.0);

    /* Terminal currents */
    *Ic = If - Ir / model->Br;
    *Ib = If / model->Bf + Ir / model->Br;
    *Ie = -(*Ic + *Ib);

    /* Conductances */
    *gbe = model->Is * exp(Vbe / Vt) / Vt;
    *gbc = model->Is * exp(Vbc / Vt) / Vt;
    *gce = GMIN;
}

/* MOSFET Level 1 model (Shichman-Hodges) */
typedef struct {
    double Vto;     /* Threshold voltage */
    double Kp;      /* Transconductance parameter */
    double lambda;  /* Channel-length modulation */
    double W;       /* Width */
    double L;       /* Length */
} hala_mosfet_model_t;

void hala_mosfet_eval_nmos(const hala_mosfet_model_t* model, double Vgs, double Vds,
                           double* Id, double* gm, double* gds) {
    double Vth = model->Vto;
    double beta = model->Kp * model->W / model->L;

    if (Vgs < Vth) {
        /* Cutoff */
        *Id = 0.0;
        *gm = 0.0;
        *gds = GMIN;
    } else if (Vds < Vgs - Vth) {
        /* Linear/triode region */
        *Id = beta * ((Vgs - Vth) * Vds - 0.5 * Vds * Vds) * (1.0 + model->lambda * Vds);
        *gm = beta * Vds * (1.0 + model->lambda * Vds);
        *gds = beta * ((Vgs - Vth) - Vds) * (1.0 + model->lambda * Vds) +
               beta * ((Vgs - Vth) * Vds - 0.5 * Vds * Vds) * model->lambda;
    } else {
        /* Saturation region */
        double Vov = Vgs - Vth;
        *Id = 0.5 * beta * Vov * Vov * (1.0 + model->lambda * Vds);
        *gm = beta * Vov * (1.0 + model->lambda * Vds);
        *gds = 0.5 * beta * Vov * Vov * model->lambda + GMIN;
    }
}

/* Capacitor companion model for transient analysis */
typedef struct {
    double C;       /* Capacitance */
    double V_prev;  /* Previous voltage */
    double I_prev;  /* Previous current */
} hala_cap_companion_t;

void hala_cap_companion_eval(hala_cap_companion_t* cap, double V, double dt,
                             double* I_eq, double* G_eq) {
    /* Trapezoidal integration */
    *G_eq = 2.0 * cap->C / dt;
    *I_eq = *G_eq * cap->V_prev + cap->I_prev;

    /* Update history */
    cap->V_prev = V;
    cap->I_prev = *G_eq * V - *I_eq;
}

/* Inductor companion model for transient analysis */
typedef struct {
    double L;       /* Inductance */
    double I_prev;  /* Previous current */
    double V_prev;  /* Previous voltage */
} hala_ind_companion_t;

void hala_ind_companion_eval(hala_ind_companion_t* ind, double V, double dt,
                             double* I_eq, double* G_eq) {
    /* Trapezoidal integration */
    *G_eq = dt / (2.0 * ind->L);
    *I_eq = ind->I_prev + *G_eq * (V + ind->V_prev);

    /* Update history */
    ind->V_prev = V;
    ind->I_prev = *I_eq;
}

/* Nonlinear device registry */
typedef enum {
    HALA_DEV_DIODE,
    HALA_DEV_BJT_NPN,
    HALA_DEV_BJT_PNP,
    HALA_DEV_NMOS,
    HALA_DEV_PMOS
} hala_device_type_t;

typedef struct {
    hala_device_type_t type;
    void* model;
    int nodes[4];  /* Up to 4 terminals */
    int num_nodes;
} hala_device_t;

/* Device evaluation for Newton-Raphson */
int hala_device_eval(const hala_device_t* dev, const double* V,
                     double* I, double* J, int* rows, int* cols, int* nnz) {
    switch (dev->type) {
        case HALA_DEV_DIODE: {
            hala_diode_model_t* model = (hala_diode_model_t*)dev->model;
            int n1 = dev->nodes[0];
            int n2 = dev->nodes[1];

            double Vd = (n1 >= 0 ? V[n1] : 0.0) - (n2 >= 0 ? V[n2] : 0.0);
            double Id, Gd;
            hala_diode_eval(model, Vd, &Id, &Gd);

            /* Current contributions */
            if (n1 >= 0) I[n1] -= Id;
            if (n2 >= 0) I[n2] += Id;

            /* Jacobian contributions */
            int idx = 0;
            if (n1 >= 0) {
                J[idx] = Gd; rows[idx] = n1; cols[idx] = n1; idx++;
                if (n2 >= 0) {
                    J[idx] = -Gd; rows[idx] = n1; cols[idx] = n2; idx++;
                }
            }
            if (n2 >= 0) {
                J[idx] = Gd; rows[idx] = n2; cols[idx] = n2; idx++;
                if (n1 >= 0) {
                    J[idx] = -Gd; rows[idx] = n2; cols[idx] = n1; idx++;
                }
            }
            *nnz = idx;
            break;
        }

        case HALA_DEV_NMOS: {
            hala_mosfet_model_t* model = (hala_mosfet_model_t*)dev->model;
            int nd = dev->nodes[0];  /* Drain */
            int ng = dev->nodes[1];  /* Gate */
            int ns = dev->nodes[2];  /* Source */

            double Vd = nd >= 0 ? V[nd] : 0.0;
            double Vg = ng >= 0 ? V[ng] : 0.0;
            double Vs = ns >= 0 ? V[ns] : 0.0;

            double Vgs = Vg - Vs;
            double Vds = Vd - Vs;

            double Id, gm, gds;
            hala_mosfet_eval_nmos(model, Vgs, Vds, &Id, &gm, &gds);

            /* Current contributions */
            if (nd >= 0) I[nd] -= Id;
            if (ns >= 0) I[ns] += Id;

            /* Jacobian (simplified) */
            int idx = 0;
            if (nd >= 0) {
                J[idx] = gds; rows[idx] = nd; cols[idx] = nd; idx++;
            }
            if (ng >= 0 && nd >= 0) {
                J[idx] = gm; rows[idx] = nd; cols[idx] = ng; idx++;
            }
            *nnz = idx;
            break;
        }

        default:
            return -1;
    }

    return 0;
}
