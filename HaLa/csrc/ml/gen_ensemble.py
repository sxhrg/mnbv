#!/usr/bin/env python3
"""Generate hala_ensemble.c"""
import os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "hala_ensemble.c")

code = r"""/**
 * hala_ensemble.c - Ensemble Learning Algorithms for HaLa
 *
 * Topic 04 implementation: Random Forest, GBDT, XGBoost (simplified).
 *
 * Pure C11, no external dependencies. Uses hala_ml.h decision tree (CART).
 * XGBoost uses custom g/h-based tree building (not CART).
 */
#define HALA_BUILDING
#include "hala_ensemble.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <float.h>
#include <stdlib.h>

/* ================================================================== */
/*  Internal Helpers                                                    */
/* ================================================================== */

/** xorshift64 PRNG */
static uint64_t xorshift64(uint64_t* state)
{
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

/** Random double in [0, 1) */
static double rand_f64(uint64_t* state)
{
    return (double)(xorshift64(state) >> 11) / (double)(1ULL << 53);
}

/** Random int in [0, max) */
static int32_t rand_int(uint64_t* state, int32_t max)
{
    if (max <= 0) return 0;
    return (int32_t)(xorshift64(state) % (uint64_t)max);
}

/** Numerically stable sigmoid */
static double ens_sigmoid(double x)
{
    if (x >= 0.0) {
        double ez = exp(-x);
        return 1.0 / (1.0 + ez);
    } else {
        double ez = exp(x);
        return ez / (1.0 + ez);
    }
}

/** Softmax in-place */
static void ens_softmax(double* row, int32_t C)
{
    double mx = row[0];
    for (int32_t c = 1; c < C; c++) {
        if (row[c] > mx) mx = row[c];
    }
    double sum = 0.0;
    for (int32_t c = 0; c < C; c++) {
        row[c] = exp(row[c] - mx);
        sum += row[c];
    }
    if (sum < 1e-300) sum = 1e-300;
    double inv = 1.0 / sum;
    for (int32_t c = 0; c < C; c++) row[c] *= inv;
}

/** Extract contiguous f64 data from hala_array_t. Caller must hala_free(). */
static double* ens_array_to_f64(const hala_array_t* arr)
{
    if (!arr) return NULL;
    double* buf = (double*)hala_alloc((size_t)arr->size * sizeof(double));
    if (!buf) return NULL;
    for (int64_t i = 0; i < arr->size; i++) {
        buf[i] = hala_array_get_f64(arr, i);
    }
    return buf;
}

/** Bootstrap sample: fill sample_idx[n] with indices drawn with replacement */
static void bootstrap_sample(int32_t* sample_idx, int32_t n, uint64_t* rng)
{
    for (int32_t i = 0; i < n; i++) {
        sample_idx[i] = rand_int(rng, n);
    }
}

/** Fisher-Yates partial shuffle to select k features from n_features */
static void select_features(int32_t* feat_buf, int32_t n_features,
                             int32_t k, uint64_t* rng)
{
    for (int32_t i = 0; i < n_features; i++) feat_buf[i] = i;
    for (int32_t i = 0; i < k && i < n_features; i++) {
        int32_t j = i + rand_int(rng, n_features - i);
        int32_t tmp = feat_buf[i];
        feat_buf[i] = feat_buf[j];
        feat_buf[j] = tmp;
    }
}

/** Predict single sample through a decision tree, return leaf value */
static double dtree_predict_one(const hala_decision_tree_t* tree,
                                 const double* x_row, int32_t n_features)
{
    if (!tree || tree->num_nodes == 0) return 0.0;
    int32_t idx = 0;
    while (tree->nodes[idx].feature_idx >= 0) {
        const hala_tree_node_t* nd = &tree->nodes[idx];
        if (nd->feature_idx < n_features &&
            x_row[nd->feature_idx] <= nd->threshold)
            idx = nd->left_child;
        else
            idx = nd->right_child;
        if (idx < 0 || idx >= tree->num_nodes) return 0.0;
    }
    return tree->nodes[idx].value;
}

/** Subsample indices: select floor(n * ratio) without replacement */
static int32_t subsample_indices(int32_t* out, int32_t n, double ratio, uint64_t* rng)
{
    int32_t k = (int32_t)(n * ratio);
    if (k < 1) k = 1;
    if (k > n) k = n;
    int32_t* buf = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
    if (!buf) {
        for (int32_t i = 0; i < k; i++) out[i] = i;
        return k;
    }
    for (int32_t i = 0; i < n; i++) buf[i] = i;
    for (int32_t i = 0; i < k; i++) {
        int32_t j = i + rand_int(rng, n - i);
        int32_t tmp = buf[i]; buf[i] = buf[j]; buf[j] = tmp;
    }
    memcpy(out, buf, (size_t)k * sizeof(int32_t));
    hala_free(buf);
    return k;
}

/* ================================================================== */
/*  1. Random Forest                                                    */
/* ================================================================== */

hala_random_forest_t* hala_rf_create(
    hala_tree_type_t type,
    int32_t n_trees,
    int32_t max_depth,
    int32_t min_samples_split,
    int32_t min_samples_leaf,
    int32_t max_features,
    uint64_t seed)
{
    if (n_trees < 1) return NULL;

    hala_random_forest_t* rf = (hala_random_forest_t*)hala_calloc(1, sizeof(hala_random_forest_t));
    if (!rf) return NULL;

    rf->trees = (hala_decision_tree_t**)hala_calloc((size_t)n_trees, sizeof(hala_decision_tree_t*));
    if (!rf->trees) { hala_free(rf); return NULL; }

    rf->n_trees = n_trees;
    rf->type = type;
    rf->max_features = max_features;
    rf->seed = seed ? seed : 42;
    rf->max_depth = (max_depth > 0) ? max_depth : 30;
    rf->min_samples_split = (min_samples_split > 1) ? min_samples_split : 2;
    rf->min_samples_leaf = (min_samples_leaf > 0) ? min_samples_leaf : 1;

    return rf;
}

void hala_rf_fit(
    hala_random_forest_t* rf,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes)
{
    if (!rf || !X || !y) return;
    if (X->ndim != 2 || y->ndim != 1) return;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n != y->shape[0] || n < 1) return;

    rf->n_features = (int32_t)p;
    rf->n_classes = n_classes;

    /* Determine max_features */
    if (rf->max_features <= 0) {
        if (rf->type == HALA_TREE_CLASSIFIER)
            rf->max_features = (int32_t)ceil(sqrt((double)p));
        else
            rf->max_features = HALA_MAX((int32_t)(p / 3), 1);
    }
    if (rf->max_features > (int32_t)p) rf->max_features = (int32_t)p;

    double* X_data = ens_array_to_f64(X);
    double* y_data = ens_array_to_f64(y);
    if (!X_data || !y_data) { hala_free(X_data); hala_free(y_data); return; }

    int32_t k = rf->max_features;
    int32_t boot_n = (int32_t)n;

    int32_t* sample_idx = (int32_t*)hala_alloc((size_t)boot_n * sizeof(int32_t));
    int32_t* feat_buf = (int32_t*)hala_alloc((size_t)p * sizeof(int32_t));
    double* X_sub = (double*)hala_alloc((size_t)boot_n * (size_t)k * sizeof(double));
    double* y_sub = (double*)hala_alloc((size_t)boot_n * sizeof(double));

    if (!sample_idx || !feat_buf || !X_sub || !y_sub) {
        hala_free(X_data); hala_free(y_data);
        hala_free(sample_idx); hala_free(feat_buf);
        hala_free(X_sub); hala_free(y_sub);
        return;
    }

    uint64_t rng = rf->seed;

    for (int32_t t = 0; t < rf->n_trees; t++) {
        bootstrap_sample(sample_idx, boot_n, &rng);
        select_features(feat_buf, (int32_t)p, k, &rng);

        /* Build sub-dataset */
        for (int32_t i = 0; i < boot_n; i++) {
            int32_t si = sample_idx[i];
            for (int32_t j = 0; j < k; j++) {
                X_sub[i * k + j] = X_data[si * p + feat_buf[j]];
            }
            y_sub[i] = y_data[si];
        }

        hala_split_criterion_t crit = (rf->type == HALA_TREE_CLASSIFIER)
            ? HALA_SPLIT_GINI : HALA_SPLIT_MSE;

        hala_decision_tree_t* tree = hala_dtree_create(
            rf->type, crit, rf->max_depth,
            rf->min_samples_split, rf->min_samples_leaf);

        if (tree) {
            int64_t sx[2] = { boot_n, k };
            hala_array_t* Xa = hala_array_from_data(X_sub, 2, sx, HALA_F64);
            int64_t sy[1] = { boot_n };
            hala_array_t* ya = hala_array_from_data(y_sub, 1, sy, HALA_F64);

            if (Xa && ya) {
                hala_dtree_fit(tree, Xa, ya, n_classes);
                /* Remap feature indices from sub-feature space to original */
                for (int32_t ni = 0; ni < tree->num_nodes; ni++) {
                    if (tree->nodes[ni].feature_idx >= 0 &&
                        tree->nodes[ni].feature_idx < k) {
                        tree->nodes[ni].feature_idx = feat_buf[tree->nodes[ni].feature_idx];
                    }
                }
                tree->n_features = (int32_t)p;
            }
            if (Xa) hala_array_decref(Xa);
            if (ya) hala_array_decref(ya);
        }
        rf->trees[t] = tree;
    }

    hala_free(X_data); hala_free(y_data);
    hala_free(sample_idx); hala_free(feat_buf);
    hala_free(X_sub); hala_free(y_sub);
}

hala_array_t* hala_rf_predict(const hala_random_forest_t* rf, const hala_array_t* X)
{
    if (!rf || !X || X->ndim != 2) return NULL;
    int64_t n = X->shape[0], p = X->shape[1];
    if (p != rf->n_features) return NULL;

    double* X_data = ens_array_to_f64(X);
    if (!X_data) return NULL;

    int64_t os[1] = { n };
    hala_array_t* out = hala_array_empty(1, os, HALA_F64);
    if (!out) { hala_free(X_data); return NULL; }
    double* dst = (double*)out->data;

    if (rf->type == HALA_TREE_CLASSIFIER && rf->n_classes > 0) {
        int32_t* votes = (int32_t*)hala_calloc((size_t)rf->n_classes, sizeof(int32_t));
        if (!votes) { hala_free(X_data); hala_array_decref(out); return NULL; }
        for (int64_t i = 0; i < n; i++) {
            const double* xi = X_data + i * p;
            memset(votes, 0, (size_t)rf->n_classes * sizeof(int32_t));
            for (int32_t t = 0; t < rf->n_trees; t++) {
                if (!rf->trees[t]) continue;
                int32_t cls = (int32_t)(dtree_predict_one(rf->trees[t], xi, (int32_t)p) + 0.5);
                if (cls >= 0 && cls < rf->n_classes) votes[cls]++;
            }
            int32_t best = 0;
            for (int32_t c = 1; c < rf->n_classes; c++)
                if (votes[c] > votes[best]) best = c;
            dst[i] = (double)best;
        }
        hala_free(votes);
    } else {
        for (int64_t i = 0; i < n; i++) {
            const double* xi = X_data + i * p;
            double sum = 0.0; int32_t cnt = 0;
            for (int32_t t = 0; t < rf->n_trees; t++) {
                if (!rf->trees[t]) continue;
                sum += dtree_predict_one(rf->trees[t], xi, (int32_t)p);
                cnt++;
            }
            dst[i] = (cnt > 0) ? sum / cnt : 0.0;
        }
    }
    hala_free(X_data);
    return out;
}

hala_array_t* hala_rf_predict_proba(const hala_random_forest_t* rf, const hala_array_t* X)
{
    if (!rf || !X || X->ndim != 2) return NULL;
    if (rf->type != HALA_TREE_CLASSIFIER || rf->n_classes <= 0) return NULL;
    int64_t n = X->shape[0], p = X->shape[1];
    if (p != rf->n_features) return NULL;

    double* X_data = ens_array_to_f64(X);
    if (!X_data) return NULL;

    int32_t C = rf->n_classes;
    int64_t os[2] = { n, C };
    hala_array_t* out = hala_array_zeros(2, os, HALA_F64);
    if (!out) { hala_free(X_data); return NULL; }
    double* dst = (double*)out->data;

    for (int64_t i = 0; i < n; i++) {
        const double* xi = X_data + i * p;
        double* row = dst + i * C;
        int32_t vt = 0;
        for (int32_t t = 0; t < rf->n_trees; t++) {
            if (!rf->trees[t]) continue;
            int32_t cls = (int32_t)(dtree_predict_one(rf->trees[t], xi, (int32_t)p) + 0.5);
            if (cls >= 0 && cls < C) row[cls] += 1.0;
            vt++;
        }
        if (vt > 0) {
            double inv = 1.0 / (double)vt;
            for (int32_t c = 0; c < C; c++) row[c] *= inv;
        }
    }
    hala_free(X_data);
    return out;
}

hala_array_t* hala_rf_feature_importance(const hala_random_forest_t* rf)
{
    if (!rf || rf->n_features <= 0) return NULL;
    int64_t sh[1] = { rf->n_features };
    hala_array_t* imp = hala_array_zeros(1, sh, HALA_F64);
    if (!imp) return NULL;
    double* data = (double*)imp->data;

    int32_t vt = 0;
    for (int32_t t = 0; t < rf->n_trees; t++) {
        if (!rf->trees[t]) continue;
        hala_array_t* ti = hala_dtree_feature_importance(rf->trees[t]);
        if (!ti) continue;
        const double* td = (const double*)ti->data;
        int32_t nf = (int32_t)ti->shape[0];
        if (nf > rf->n_features) nf = rf->n_features;
        for (int32_t f = 0; f < nf; f++) data[f] += td[f];
        vt++;
        hala_array_decref(ti);
    }
    if (vt > 0) {
        double inv = 1.0 / (double)vt;
        for (int32_t f = 0; f < rf->n_features; f++) data[f] *= inv;
    }
    double total = 0.0;
    for (int32_t f = 0; f < rf->n_features; f++) total += data[f];
    if (total > 1e-15)
        for (int32_t f = 0; f < rf->n_features; f++) data[f] /= total;
    return imp;
}

double hala_rf_oob_score(const hala_random_forest_t* rf,
                          const hala_array_t* X, const hala_array_t* y)
{
    if (!rf || !X || !y || X->ndim != 2 || y->ndim != 1) return 0.0;
    int64_t n = X->shape[0], p = X->shape[1];
    if (n != y->shape[0] || p != rf->n_features) return 0.0;

    double* X_data = ens_array_to_f64(X);
    double* y_data = ens_array_to_f64(y);
    if (!X_data || !y_data) { hala_free(X_data); hala_free(y_data); return 0.0; }

    int32_t boot_n = (int32_t)n;
    int32_t* oob_count = (int32_t*)hala_calloc((size_t)n, sizeof(int32_t));
    double* oob_sum = NULL;
    int32_t* oob_votes = NULL;

    if (rf->type == HALA_TREE_CLASSIFIER && rf->n_classes > 0)
        oob_votes = (int32_t*)hala_calloc((size_t)(n * rf->n_classes), sizeof(int32_t));
    else
        oob_sum = (double*)hala_calloc((size_t)n, sizeof(double));

    int32_t* sidx = (int32_t*)hala_alloc((size_t)boot_n * sizeof(int32_t));
    uint8_t* in_bag = (uint8_t*)hala_calloc((size_t)n, sizeof(uint8_t));
    int32_t* fbuf = (int32_t*)hala_alloc((size_t)p * sizeof(int32_t));

    if (!oob_count || !sidx || !in_bag || !fbuf ||
        (rf->type == HALA_TREE_CLASSIFIER && rf->n_classes > 0 && !oob_votes) ||
        (!(rf->type == HALA_TREE_CLASSIFIER && rf->n_classes > 0) && !oob_sum)) {
        hala_free(X_data); hala_free(y_data); hala_free(oob_count);
        hala_free(oob_sum); hala_free(oob_votes);
        hala_free(sidx); hala_free(in_bag); hala_free(fbuf);
        return 0.0;
    }

    uint64_t rng = rf->seed;
    for (int32_t t = 0; t < rf->n_trees; t++) {
        bootstrap_sample(sidx, boot_n, &rng);
        select_features(fbuf, (int32_t)p, rf->max_features, &rng);
        if (!rf->trees[t]) continue;

        memset(in_bag, 0, (size_t)n);
        for (int32_t i = 0; i < boot_n; i++) in_bag[sidx[i]] = 1;

        for (int64_t i = 0; i < n; i++) {
            if (in_bag[i]) continue;
            double v = dtree_predict_one(rf->trees[t], X_data + i * p, (int32_t)p);
            if (rf->type == HALA_TREE_CLASSIFIER && rf->n_classes > 0) {
                int32_t cls = (int32_t)(v + 0.5);
                if (cls >= 0 && cls < rf->n_classes)
                    oob_votes[i * rf->n_classes + cls]++;
            } else {
                oob_sum[i] += v;
            }
            oob_count[i]++;
        }
    }

    double score = 0.0;
    int64_t n_oob = 0;
    if (rf->type == HALA_TREE_CLASSIFIER && rf->n_classes > 0) {
        int64_t correct = 0;
        for (int64_t i = 0; i < n; i++) {
            if (oob_count[i] == 0) continue;
            n_oob++;
            int32_t* row = oob_votes + i * rf->n_classes;
            int32_t best = 0;
            for (int32_t c = 1; c < rf->n_classes; c++)
                if (row[c] > row[best]) best = c;
            if (best == (int32_t)(y_data[i] + 0.5)) correct++;
        }
        score = (n_oob > 0) ? (double)correct / (double)n_oob : 0.0;
    } else {
        double sse = 0.0, sst = 0.0, ym = 0.0;
        for (int64_t i = 0; i < n; i++)
            if (oob_count[i] > 0) { ym += y_data[i]; n_oob++; }
        if (n_oob > 0) ym /= (double)n_oob;
        for (int64_t i = 0; i < n; i++) {
            if (oob_count[i] == 0) continue;
            double pred = oob_sum[i] / (double)oob_count[i];
            double e = y_data[i] - pred; sse += e * e;
            double d = y_data[i] - ym; sst += d * d;
        }
        score = (sst > 1e-15) ? 1.0 - sse / sst : 0.0;
    }

    hala_free(X_data); hala_free(y_data); hala_free(oob_count);
    hala_free(oob_sum); hala_free(oob_votes);
    hala_free(sidx); hala_free(in_bag); hala_free(fbuf);
    return score;
}

void hala_rf_destroy(hala_random_forest_t* rf)
{
    if (!rf) return;
    if (rf->trees) {
        for (int32_t t = 0; t < rf->n_trees; t++)
            if (rf->trees[t]) hala_dtree_destroy(rf->trees[t]);
        hala_free(rf->trees);
    }
    hala_free(rf);
}
"""

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write(code)
print("Part 1 (helpers + RF) written to", OUT)
