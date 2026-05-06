/**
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

/* ================================================================== */
/*  2. Gradient Boosting Decision Tree (GBDT)                          */
/* ================================================================== */

hala_gbdt_t* hala_gbdt_create(
    hala_tree_type_t type,
    int32_t n_trees,
    int32_t max_depth,
    double learning_rate,
    int32_t min_samples_split,
    int32_t min_samples_leaf,
    double subsample)
{
    if (n_trees < 1) return NULL;

    hala_gbdt_t* g = (hala_gbdt_t*)hala_calloc(1, sizeof(hala_gbdt_t));
    if (!g) return NULL;

    g->n_trees = n_trees;
    g->type = type;
    g->learning_rate = (learning_rate > 0.0) ? learning_rate : 0.1;
    g->max_depth = (max_depth > 0) ? max_depth : 3;
    g->min_samples_split = (min_samples_split > 1) ? min_samples_split : 2;
    g->min_samples_leaf = (min_samples_leaf > 0) ? min_samples_leaf : 1;
    g->subsample = (subsample > 0.0 && subsample <= 1.0) ? subsample : 1.0;

    return g;
}

/**
 * Fit a regression tree on (X_data, residuals) using only sample indices in sub_idx.
 * For GBDT binary classification, after fitting we update leaf values:
 *   leaf_value = sum(residual) / sum(p*(1-p))
 * where p = sigmoid(F) for samples in that leaf.
 */
static hala_decision_tree_t* gbdt_fit_one_tree(
    const double* X_data, const double* residuals,
    int64_t n_samples, int32_t n_features,
    const int32_t* sub_idx, int32_t sub_n,
    int32_t max_depth, int32_t min_samples_split, int32_t min_samples_leaf)
{
    (void)n_samples;

    /* Build sub-arrays for the tree */
    double* Xsub = (double*)hala_alloc((size_t)sub_n * (size_t)n_features * sizeof(double));
    double* ysub = (double*)hala_alloc((size_t)sub_n * sizeof(double));
    if (!Xsub || !ysub) { hala_free(Xsub); hala_free(ysub); return NULL; }

    for (int32_t i = 0; i < sub_n; i++) {
        int32_t si = sub_idx[i];
        memcpy(Xsub + (size_t)i * n_features,
               X_data + (size_t)si * n_features,
               (size_t)n_features * sizeof(double));
        ysub[i] = residuals[si];
    }

    hala_decision_tree_t* tree = hala_dtree_create(
        HALA_TREE_REGRESSOR, HALA_SPLIT_MSE,
        max_depth, min_samples_split, min_samples_leaf);

    if (tree) {
        int64_t sx[2] = { sub_n, n_features };
        hala_array_t* Xa = hala_array_from_data(Xsub, 2, sx, HALA_F64);
        int64_t sy[1] = { sub_n };
        hala_array_t* ya = hala_array_from_data(ysub, 1, sy, HALA_F64);
        if (Xa && ya) {
            hala_dtree_fit(tree, Xa, ya, 0);
        }
        if (Xa) hala_array_decref(Xa);
        if (ya) hala_array_decref(ya);
    }

    hala_free(Xsub);
    hala_free(ysub);
    return tree;
}

/**
 * Update leaf values for binary classification GBDT.
 * For each leaf: w = sum(residual_i) / sum(abs_residual_i * (1 - abs_residual_i))
 * where residual = y - p, so |residual| approximation uses p*(1-p).
 */
static void gbdt_update_leaves_binary(
    hala_decision_tree_t* tree,
    const double* X_data, const double* F_vals,
    const double* y_data,
    int64_t n_samples, int32_t n_features)
{
    if (!tree || tree->num_nodes == 0) return;

    /* For each leaf, accumulate sum_r and sum_h */
    double* sum_r = (double*)hala_calloc((size_t)tree->num_nodes, sizeof(double));
    double* sum_h = (double*)hala_calloc((size_t)tree->num_nodes, sizeof(double));
    if (!sum_r || !sum_h) { hala_free(sum_r); hala_free(sum_h); return; }

    for (int64_t i = 0; i < n_samples; i++) {
        /* Traverse to leaf */
        int32_t idx = 0;
        while (tree->nodes[idx].feature_idx >= 0) {
            const hala_tree_node_t* nd = &tree->nodes[idx];
            if (nd->feature_idx < n_features &&
                X_data[i * n_features + nd->feature_idx] <= nd->threshold)
                idx = nd->left_child;
            else
                idx = nd->right_child;
            if (idx < 0 || idx >= tree->num_nodes) { idx = 0; break; }
        }

        double p = ens_sigmoid(F_vals[i]);
        double r = y_data[i] - p;
        double h = p * (1.0 - p);
        if (h < 1e-12) h = 1e-12;

        sum_r[idx] += r;
        sum_h[idx] += h;
    }

    /* Update leaf values */
    for (int32_t i = 0; i < tree->num_nodes; i++) {
        if (tree->nodes[i].feature_idx < 0) {
            if (sum_h[i] > 1e-12)
                tree->nodes[i].value = sum_r[i] / sum_h[i];
            else
                tree->nodes[i].value = 0.0;
        }
    }

    hala_free(sum_r);
    hala_free(sum_h);
}

void hala_gbdt_fit(
    hala_gbdt_t* gbdt,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes)
{
    if (!gbdt || !X || !y) return;
    if (X->ndim != 2 || y->ndim != 1) return;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n != y->shape[0] || n < 1) return;

    gbdt->n_features = (int32_t)p;
    gbdt->n_classes = n_classes;

    double* X_data = ens_array_to_f64(X);
    double* y_data = ens_array_to_f64(y);
    if (!X_data || !y_data) { hala_free(X_data); hala_free(y_data); return; }

    double lr = gbdt->learning_rate;
    uint64_t rng = 12345;

    if (n_classes <= 2) {
        /* ── Regression or Binary Classification ── */
        int32_t total_trees = gbdt->n_trees;
        gbdt->trees_per_class = total_trees;

        gbdt->trees = (hala_decision_tree_t**)hala_calloc((size_t)total_trees,
            sizeof(hala_decision_tree_t*));
        gbdt->tree_weights = (double*)hala_alloc((size_t)total_trees * sizeof(double));
        gbdt->loss_history = (double*)hala_alloc((size_t)total_trees * sizeof(double));
        if (!gbdt->trees || !gbdt->tree_weights || !gbdt->loss_history) {
            hala_free(X_data); hala_free(y_data);
            return;
        }

        /* F[i] = initial prediction */
        double* F = (double*)hala_alloc((size_t)n * sizeof(double));
        double* residuals = (double*)hala_alloc((size_t)n * sizeof(double));
        int32_t* sub_idx = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
        if (!F || !residuals || !sub_idx) {
            hala_free(X_data); hala_free(y_data);
            hala_free(F); hala_free(residuals); hala_free(sub_idx);
            return;
        }

        if (n_classes == 2) {
            /* Binary classification: initial = log(p/(1-p)) */
            double pos = 0.0;
            for (int64_t i = 0; i < n; i++) pos += y_data[i];
            double pmean = pos / (double)n;
            if (pmean < 1e-7) pmean = 1e-7;
            if (pmean > 1.0 - 1e-7) pmean = 1.0 - 1e-7;
            gbdt->initial_prediction = log(pmean / (1.0 - pmean));
        } else {
            /* Regression: initial = mean(y) */
            double s = 0.0;
            for (int64_t i = 0; i < n; i++) s += y_data[i];
            gbdt->initial_prediction = s / (double)n;
        }

        for (int64_t i = 0; i < n; i++) F[i] = gbdt->initial_prediction;

        for (int32_t t = 0; t < total_trees; t++) {
            /* Compute residuals (negative gradient) */
            if (n_classes == 2) {
                for (int64_t i = 0; i < n; i++)
                    residuals[i] = y_data[i] - ens_sigmoid(F[i]);
            } else {
                for (int64_t i = 0; i < n; i++)
                    residuals[i] = y_data[i] - F[i];
            }

            /* Subsample */
            int32_t sub_n;
            if (gbdt->subsample < 1.0 - 1e-9) {
                sub_n = subsample_indices(sub_idx, (int32_t)n, gbdt->subsample, &rng);
            } else {
                sub_n = (int32_t)n;
                for (int32_t i = 0; i < sub_n; i++) sub_idx[i] = i;
            }

            /* Fit tree on residuals */
            hala_decision_tree_t* tree = gbdt_fit_one_tree(
                X_data, residuals, n, (int32_t)p,
                sub_idx, sub_n,
                gbdt->max_depth, gbdt->min_samples_split, gbdt->min_samples_leaf);

            if (tree && n_classes == 2) {
                /* Update leaf values for binary classification */
                gbdt_update_leaves_binary(tree, X_data, F, y_data, n, (int32_t)p);
            }

            /* Update F */
            if (tree) {
                for (int64_t i = 0; i < n; i++) {
                    double pred = dtree_predict_one(tree, X_data + i * p, (int32_t)p);
                    F[i] += lr * pred;
                }
            }

            gbdt->trees[t] = tree;
            gbdt->tree_weights[t] = lr;

            /* Compute training loss */
            double loss = 0.0;
            if (n_classes == 2) {
                for (int64_t i = 0; i < n; i++) {
                    double pi = ens_sigmoid(F[i]);
                    if (pi < 1e-15) pi = 1e-15;
                    if (pi > 1.0 - 1e-15) pi = 1.0 - 1e-15;
                    loss -= y_data[i] * log(pi) + (1.0 - y_data[i]) * log(1.0 - pi);
                }
            } else {
                for (int64_t i = 0; i < n; i++) {
                    double e = y_data[i] - F[i];
                    loss += e * e;
                }
            }
            gbdt->loss_history[t] = loss / (double)n;
        }

        gbdt->loss_history_len = total_trees;
        hala_free(F); hala_free(residuals); hala_free(sub_idx);

    } else {
        /* ── Multiclass: one-vs-all with softmax ── */
        int32_t K = n_classes;
        int32_t total_trees = gbdt->n_trees * K;
        gbdt->trees_per_class = gbdt->n_trees;
        gbdt->n_classes = K;

        gbdt->trees = (hala_decision_tree_t**)hala_calloc((size_t)total_trees,
            sizeof(hala_decision_tree_t*));
        gbdt->tree_weights = (double*)hala_alloc((size_t)total_trees * sizeof(double));
        gbdt->loss_history = (double*)hala_alloc((size_t)gbdt->n_trees * sizeof(double));
        gbdt->initial_predictions = (double*)hala_calloc((size_t)K, sizeof(double));
        if (!gbdt->trees || !gbdt->tree_weights || !gbdt->loss_history ||
            !gbdt->initial_predictions) {
            hala_free(X_data); hala_free(y_data);
            return;
        }

        /* F[i*K + c] = raw score for sample i, class c */
        double* F = (double*)hala_calloc((size_t)(n * K), sizeof(double));
        double* probs = (double*)hala_alloc((size_t)K * sizeof(double));
        double* residuals = (double*)hala_alloc((size_t)n * sizeof(double));
        int32_t* sub_idx = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
        if (!F || !probs || !residuals || !sub_idx) {
            hala_free(X_data); hala_free(y_data);
            hala_free(F); hala_free(probs); hala_free(residuals); hala_free(sub_idx);
            return;
        }

        /* Initial predictions: log(class_freq) */
        double* class_counts = (double*)hala_calloc((size_t)K, sizeof(double));
        if (class_counts) {
            for (int64_t i = 0; i < n; i++) {
                int32_t c = (int32_t)(y_data[i] + 0.5);
                if (c >= 0 && c < K) class_counts[c] += 1.0;
            }
            for (int32_t c = 0; c < K; c++) {
                double freq = class_counts[c] / (double)n;
                if (freq < 1e-7) freq = 1e-7;
                gbdt->initial_predictions[c] = log(freq);
            }
            hala_free(class_counts);
        }

        for (int64_t i = 0; i < n; i++)
            for (int32_t c = 0; c < K; c++)
                F[i * K + c] = gbdt->initial_predictions[c];

        for (int32_t t = 0; t < gbdt->n_trees; t++) {
            /* Compute probabilities via softmax */
            double loss = 0.0;
            for (int64_t i = 0; i < n; i++) {
                double* fi = F + i * K;
                memcpy(probs, fi, (size_t)K * sizeof(double));
                ens_softmax(probs, K);

                int32_t yi = (int32_t)(y_data[i] + 0.5);

                /* Log-loss */
                if (yi >= 0 && yi < K) {
                    double pk = probs[yi];
                    if (pk < 1e-15) pk = 1e-15;
                    loss -= log(pk);
                }

                /* For each class, fit a tree on residual = (y==c) - prob_c */
                for (int32_t c = 0; c < K; c++) {
                    /* We store residuals temporarily, then fit tree for class c below */
                }
            }
            gbdt->loss_history[t] = loss / (double)n;

            /* For each class c, compute residuals and fit tree */
            for (int32_t c = 0; c < K; c++) {
                for (int64_t i = 0; i < n; i++) {
                    double* fi = F + i * K;
                    memcpy(probs, fi, (size_t)K * sizeof(double));
                    ens_softmax(probs, K);
                    int32_t yi = (int32_t)(y_data[i] + 0.5);
                    residuals[i] = ((yi == c) ? 1.0 : 0.0) - probs[c];
                }

                int32_t sub_n;
                if (gbdt->subsample < 1.0 - 1e-9)
                    sub_n = subsample_indices(sub_idx, (int32_t)n, gbdt->subsample, &rng);
                else {
                    sub_n = (int32_t)n;
                    for (int32_t i = 0; i < sub_n; i++) sub_idx[i] = i;
                }

                hala_decision_tree_t* tree = gbdt_fit_one_tree(
                    X_data, residuals, n, (int32_t)p,
                    sub_idx, sub_n,
                    gbdt->max_depth, gbdt->min_samples_split, gbdt->min_samples_leaf);

                int32_t tidx = t * K + c;
                gbdt->trees[tidx] = tree;
                gbdt->tree_weights[tidx] = lr;

                /* Update F for class c */
                if (tree) {
                    for (int64_t i = 0; i < n; i++) {
                        double pred = dtree_predict_one(tree, X_data + i * p, (int32_t)p);
                        F[i * K + c] += lr * pred;
                    }
                }
            }
        }

        gbdt->loss_history_len = gbdt->n_trees;
        hala_free(F); hala_free(probs); hala_free(residuals); hala_free(sub_idx);
    }

    hala_free(X_data);
    hala_free(y_data);
}

hala_array_t* hala_gbdt_predict(const hala_gbdt_t* gbdt, const hala_array_t* X)
{
    if (!gbdt || !X || X->ndim != 2 || !gbdt->trees) return NULL;
    int64_t n = X->shape[0], p = X->shape[1];
    if (p != gbdt->n_features) return NULL;

    double* X_data = ens_array_to_f64(X);
    if (!X_data) return NULL;

    int64_t os[1] = { n };
    hala_array_t* out = hala_array_empty(1, os, HALA_F64);
    if (!out) { hala_free(X_data); return NULL; }
    double* dst = (double*)out->data;

    if (gbdt->n_classes <= 2) {
        for (int64_t i = 0; i < n; i++) {
            const double* xi = X_data + i * p;
            double F = gbdt->initial_prediction;
            for (int32_t t = 0; t < gbdt->trees_per_class; t++) {
                if (!gbdt->trees[t]) continue;
                F += gbdt->tree_weights[t] *
                     dtree_predict_one(gbdt->trees[t], xi, (int32_t)p);
            }
            if (gbdt->n_classes == 2)
                dst[i] = (ens_sigmoid(F) >= 0.5) ? 1.0 : 0.0;
            else
                dst[i] = F;
        }
    } else {
        int32_t K = gbdt->n_classes;
        double* scores = (double*)hala_alloc((size_t)K * sizeof(double));
        if (!scores) { hala_free(X_data); hala_array_decref(out); return NULL; }

        for (int64_t i = 0; i < n; i++) {
            const double* xi = X_data + i * p;
            for (int32_t c = 0; c < K; c++)
                scores[c] = gbdt->initial_predictions ? gbdt->initial_predictions[c] : 0.0;

            for (int32_t t = 0; t < gbdt->trees_per_class; t++) {
                for (int32_t c = 0; c < K; c++) {
                    int32_t tidx = t * K + c;
                    if (tidx >= gbdt->trees_per_class * K) break;
                    if (!gbdt->trees[tidx]) continue;
                    scores[c] += gbdt->tree_weights[tidx] *
                        dtree_predict_one(gbdt->trees[tidx], xi, (int32_t)p);
                }
            }

            int32_t best = 0;
            for (int32_t c = 1; c < K; c++)
                if (scores[c] > scores[best]) best = c;
            dst[i] = (double)best;
        }
        hala_free(scores);
    }

    hala_free(X_data);
    return out;
}

hala_array_t* hala_gbdt_predict_proba(const hala_gbdt_t* gbdt, const hala_array_t* X)
{
    if (!gbdt || !X || X->ndim != 2 || !gbdt->trees) return NULL;
    if (gbdt->n_classes < 2) return NULL;
    int64_t n = X->shape[0], p = X->shape[1];
    if (p != gbdt->n_features) return NULL;

    double* X_data = ens_array_to_f64(X);
    if (!X_data) return NULL;

    int32_t K = gbdt->n_classes;

    if (K == 2) {
        int64_t os[1] = { n };
        hala_array_t* out = hala_array_empty(1, os, HALA_F64);
        if (!out) { hala_free(X_data); return NULL; }
        double* dst = (double*)out->data;

        for (int64_t i = 0; i < n; i++) {
            const double* xi = X_data + i * p;
            double F = gbdt->initial_prediction;
            for (int32_t t = 0; t < gbdt->trees_per_class; t++) {
                if (!gbdt->trees[t]) continue;
                F += gbdt->tree_weights[t] *
                     dtree_predict_one(gbdt->trees[t], xi, (int32_t)p);
            }
            dst[i] = ens_sigmoid(F);
        }
        hala_free(X_data);
        return out;
    } else {
        int64_t os[2] = { n, K };
        hala_array_t* out = hala_array_empty(2, os, HALA_F64);
        if (!out) { hala_free(X_data); return NULL; }
        double* dst = (double*)out->data;

        for (int64_t i = 0; i < n; i++) {
            const double* xi = X_data + i * p;
            double* row = dst + i * K;
            for (int32_t c = 0; c < K; c++)
                row[c] = gbdt->initial_predictions ? gbdt->initial_predictions[c] : 0.0;

            for (int32_t t = 0; t < gbdt->trees_per_class; t++) {
                for (int32_t c = 0; c < K; c++) {
                    int32_t tidx = t * K + c;
                    if (!gbdt->trees[tidx]) continue;
                    row[c] += gbdt->tree_weights[tidx] *
                        dtree_predict_one(gbdt->trees[tidx], xi, (int32_t)p);
                }
            }
            ens_softmax(row, K);
        }
        hala_free(X_data);
        return out;
    }
}

hala_array_t* hala_gbdt_feature_importance(const hala_gbdt_t* gbdt)
{
    if (!gbdt || gbdt->n_features <= 0 || !gbdt->trees) return NULL;
    int64_t sh[1] = { gbdt->n_features };
    hala_array_t* imp = hala_array_zeros(1, sh, HALA_F64);
    if (!imp) return NULL;
    double* data = (double*)imp->data;

    int32_t total = (gbdt->n_classes > 2)
        ? gbdt->trees_per_class * gbdt->n_classes
        : gbdt->trees_per_class;
    int32_t vt = 0;

    for (int32_t t = 0; t < total; t++) {
        if (!gbdt->trees[t]) continue;
        hala_array_t* ti = hala_dtree_feature_importance(gbdt->trees[t]);
        if (!ti) continue;
        const double* td = (const double*)ti->data;
        int32_t nf = (int32_t)ti->shape[0];
        if (nf > gbdt->n_features) nf = gbdt->n_features;
        for (int32_t f = 0; f < nf; f++) data[f] += td[f];
        vt++;
        hala_array_decref(ti);
    }

    if (vt > 0) {
        double inv = 1.0 / (double)vt;
        for (int32_t f = 0; f < gbdt->n_features; f++) data[f] *= inv;
    }
    double total_imp = 0.0;
    for (int32_t f = 0; f < gbdt->n_features; f++) total_imp += data[f];
    if (total_imp > 1e-15)
        for (int32_t f = 0; f < gbdt->n_features; f++) data[f] /= total_imp;
    return imp;
}

void hala_gbdt_destroy(hala_gbdt_t* gbdt)
{
    if (!gbdt) return;
    if (gbdt->trees) {
        int32_t total = (gbdt->n_classes > 2)
            ? gbdt->trees_per_class * gbdt->n_classes
            : gbdt->trees_per_class;
        for (int32_t t = 0; t < total; t++)
            if (gbdt->trees[t]) hala_dtree_destroy(gbdt->trees[t]);
        hala_free(gbdt->trees);
    }
    hala_free(gbdt->tree_weights);
    hala_free(gbdt->loss_history);
    hala_free(gbdt->initial_predictions);
    hala_free(gbdt);
}

/* ================================================================== */
/*  3. XGBoost (simplified)                                            */
/* ================================================================== */

typedef struct {
    int32_t index;
    double  value;
} hala_feature_rank_item_t;

typedef struct {
    int32_t sample_index;
    double  value;
} hala_xgb_sort_item_t;

typedef struct {
    const double* X_data;
    const double* gradients;
    const double* hessians;
    int32_t       n_features;
    const int32_t* feature_ids;
    int32_t       feature_count;
    int32_t       max_depth;
    double        reg_lambda;
    double        reg_alpha;
    double        gamma;
    double        min_child_weight;
} hala_xgb_build_context_t;

static int xgb_compare_sort_item(const void* lhs, const void* rhs)
{
    const hala_xgb_sort_item_t* a = (const hala_xgb_sort_item_t*)lhs;
    const hala_xgb_sort_item_t* b = (const hala_xgb_sort_item_t*)rhs;
    if (a->value < b->value) return -1;
    if (a->value > b->value) return 1;
    return (a->sample_index > b->sample_index) - (a->sample_index < b->sample_index);
}

static int feature_rank_compare_desc(const void* lhs, const void* rhs)
{
    const hala_feature_rank_item_t* a = (const hala_feature_rank_item_t*)lhs;
    const hala_feature_rank_item_t* b = (const hala_feature_rank_item_t*)rhs;
    if (a->value < b->value) return 1;
    if (a->value > b->value) return -1;
    return (a->index > b->index) - (a->index < b->index);
}

static double xgb_soft_threshold(double grad, double alpha)
{
    if (grad > alpha) return grad - alpha;
    if (grad < -alpha) return grad + alpha;
    return 0.0;
}

static double xgb_split_score(double sum_grad, double sum_hess,
                               double reg_lambda, double reg_alpha)
{
    double regularized_grad = xgb_soft_threshold(sum_grad, reg_alpha);
    double denom = sum_hess + reg_lambda;
    if (fabs(regularized_grad) < 1e-15 || denom < 1e-15) return 0.0;
    return (regularized_grad * regularized_grad) / denom;
}

static double xgb_leaf_weight(double sum_grad, double sum_hess,
                               double reg_lambda, double reg_alpha)
{
    double regularized_grad = xgb_soft_threshold(sum_grad, reg_alpha);
    double denom = sum_hess + reg_lambda;
    if (fabs(regularized_grad) < 1e-15 || denom < 1e-15) return 0.0;
    return -regularized_grad / denom;
}

static void xgb_tree_clear(hala_xgb_tree_t* tree)
{
    if (!tree) return;
    hala_free(tree->nodes);
    tree->nodes = NULL;
    tree->num_nodes = 0;
    tree->capacity = 0;
}

static bool xgb_tree_reserve_nodes(hala_xgb_tree_t* tree, int32_t min_capacity)
{
    if (!tree) return false;
    if (min_capacity <= tree->capacity) return true;

    int32_t new_capacity = (tree->capacity > 0) ? tree->capacity : 16;
    while (new_capacity < min_capacity) {
        int64_t doubled = (int64_t)new_capacity * 2;
        new_capacity = (doubled > INT32_MAX) ? min_capacity : (int32_t)doubled;
        if (new_capacity < min_capacity && new_capacity == INT32_MAX) break;
    }

    hala_xgb_node_t* nodes = (hala_xgb_node_t*)hala_calloc(
        (size_t)new_capacity, sizeof(hala_xgb_node_t));
    if (!nodes) return false;

    if (tree->nodes && tree->num_nodes > 0) {
        memcpy(nodes, tree->nodes, (size_t)tree->num_nodes * sizeof(hala_xgb_node_t));
    }
    hala_free(tree->nodes);

    tree->nodes = nodes;
    tree->capacity = new_capacity;
    return true;
}

static int32_t xgb_tree_add_node(hala_xgb_tree_t* tree)
{
    if (!tree) return -1;
    if (tree->num_nodes >= tree->capacity &&
        !xgb_tree_reserve_nodes(tree, tree->num_nodes + 1)) {
        return -1;
    }

    int32_t node_index = tree->num_nodes++;
    hala_xgb_node_t* node = &tree->nodes[node_index];
    memset(node, 0, sizeof(*node));
    node->feature_idx = -1;
    node->left_child = -1;
    node->right_child = -1;
    return node_index;
}

static double xgb_tree_predict_one(const hala_xgb_tree_t* tree,
                                    const double* x_row, int32_t n_features)
{
    if (!tree || !tree->nodes || tree->num_nodes < 1) return 0.0;

    int32_t node_index = 0;
    while (node_index >= 0 && node_index < tree->num_nodes) {
        const hala_xgb_node_t* node = &tree->nodes[node_index];
        if (node->feature_idx < 0) return node->value;

        if (node->feature_idx < n_features &&
            x_row[node->feature_idx] <= node->threshold) {
            node_index = node->left_child;
        } else {
            node_index = node->right_child;
        }
    }
    return 0.0;
}

static int32_t xgb_feature_subset_count(int32_t n_features, double colsample_bytree)
{
    int32_t count = (int32_t)ceil((double)n_features * colsample_bytree);
    if (count < 1) count = 1;
    if (count > n_features) count = n_features;
    return count;
}

static int32_t xgb_tree_capacity_hint(int32_t sample_count)
{
    int64_t capacity = (sample_count > 0) ? ((int64_t)sample_count * 2 - 1) : 1;
    if (capacity < 16) capacity = 16;
    if (capacity > INT32_MAX) capacity = INT32_MAX;
    return (int32_t)capacity;
}

static bool xgb_find_best_split(
    const hala_xgb_build_context_t* ctx,
    const int32_t* sample_idx,
    int32_t sample_count,
    double sum_grad,
    double sum_hess,
    int32_t* best_feature,
    double* best_threshold,
    double* best_gain,
    double* best_left_grad,
    double* best_left_hess)
{
    if (!ctx || !sample_idx || sample_count < 2 ||
        !best_feature || !best_threshold || !best_gain ||
        !best_left_grad || !best_left_hess) {
        return false;
    }

    hala_xgb_sort_item_t* items = (hala_xgb_sort_item_t*)hala_alloc(
        (size_t)sample_count * sizeof(hala_xgb_sort_item_t));
    if (!items) return false;

    double parent_score = xgb_split_score(
        sum_grad, sum_hess, ctx->reg_lambda, ctx->reg_alpha);
    bool found = false;

    *best_feature = -1;
    *best_threshold = 0.0;
    *best_gain = 0.0;
    *best_left_grad = 0.0;
    *best_left_hess = 0.0;

    for (int32_t fi = 0; fi < ctx->feature_count; fi++) {
        int32_t feature = ctx->feature_ids[fi];
        double left_grad = 0.0;
        double left_hess = 0.0;

        for (int32_t i = 0; i < sample_count; i++) {
            int32_t sample = sample_idx[i];
            items[i].sample_index = sample;
            items[i].value = ctx->X_data[(int64_t)sample * ctx->n_features + feature];
        }
        qsort(items, (size_t)sample_count, sizeof(hala_xgb_sort_item_t), xgb_compare_sort_item);

        for (int32_t i = 0; i < sample_count - 1; i++) {
            int32_t sample = items[i].sample_index;
            left_grad += ctx->gradients[sample];
            left_hess += ctx->hessians[sample];

            if (fabs(items[i].value - items[i + 1].value) < 1e-15) continue;
            if (left_hess < ctx->min_child_weight) continue;

            double right_grad = sum_grad - left_grad;
            double right_hess = sum_hess - left_hess;
            if (right_hess < ctx->min_child_weight) continue;

            double gain = 0.5 * (
                xgb_split_score(left_grad, left_hess, ctx->reg_lambda, ctx->reg_alpha) +
                xgb_split_score(right_grad, right_hess, ctx->reg_lambda, ctx->reg_alpha) -
                parent_score) - ctx->gamma;

            if (gain > *best_gain + 1e-15) {
                *best_gain = gain;
                *best_feature = feature;
                *best_threshold = items[i].value +
                    (items[i + 1].value - items[i].value) * 0.5;
                *best_left_grad = left_grad;
                *best_left_hess = left_hess;
                found = true;
            }
        }
    }

    hala_free(items);
    return found;
}

static int32_t xgb_build_node_recursive(
    hala_xgb_tree_t* tree,
    const hala_xgb_build_context_t* ctx,
    const int32_t* sample_idx,
    int32_t sample_count,
    int32_t depth,
    double sum_grad,
    double sum_hess)
{
    if (!tree || !ctx || !sample_idx || sample_count < 1) return -1;

    int32_t node_index = xgb_tree_add_node(tree);
    if (node_index < 0) return -1;

    hala_xgb_node_t* node = &tree->nodes[node_index];
    node->sum_grad = sum_grad;
    node->sum_hess = sum_hess;
    node->n_samples = sample_count;
    node->value = xgb_leaf_weight(
        sum_grad, sum_hess, ctx->reg_lambda, ctx->reg_alpha);
    node->gain = 0.0;

    if (depth >= ctx->max_depth || sample_count < 2 ||
        sum_hess < ctx->min_child_weight) {
        return node_index;
    }

    int32_t best_feature = -1;
    double best_threshold = 0.0;
    double best_gain = 0.0;
    double best_left_grad = 0.0;
    double best_left_hess = 0.0;

    if (!xgb_find_best_split(
            ctx, sample_idx, sample_count, sum_grad, sum_hess,
            &best_feature, &best_threshold, &best_gain,
            &best_left_grad, &best_left_hess)) {
        return node_index;
    }

    double right_grad = sum_grad - best_left_grad;
    double right_hess = sum_hess - best_left_hess;
    if (best_gain <= 1e-15 || best_left_hess < ctx->min_child_weight ||
        right_hess < ctx->min_child_weight) {
        return node_index;
    }

    int32_t* left_idx = (int32_t*)hala_alloc((size_t)sample_count * sizeof(int32_t));
    int32_t* right_idx = (int32_t*)hala_alloc((size_t)sample_count * sizeof(int32_t));
    if (!left_idx || !right_idx) {
        hala_free(left_idx);
        hala_free(right_idx);
        return node_index;
    }

    int32_t left_count = 0;
    int32_t right_count = 0;
    for (int32_t i = 0; i < sample_count; i++) {
        int32_t sample = sample_idx[i];
        double feature_value = ctx->X_data[(int64_t)sample * ctx->n_features + best_feature];
        if (feature_value <= best_threshold) {
            left_idx[left_count++] = sample;
        } else {
            right_idx[right_count++] = sample;
        }
    }

    if (left_count < 1 || right_count < 1) {
        hala_free(left_idx);
        hala_free(right_idx);
        return node_index;
    }

    int32_t left_child = xgb_build_node_recursive(
        tree, ctx, left_idx, left_count, depth + 1,
        best_left_grad, best_left_hess);
    int32_t right_child = xgb_build_node_recursive(
        tree, ctx, right_idx, right_count, depth + 1,
        right_grad, right_hess);

    hala_free(left_idx);
    hala_free(right_idx);

    if (left_child < 0 || right_child < 0) {
        return node_index;
    }

    node->feature_idx = best_feature;
    node->threshold = best_threshold;
    node->left_child = left_child;
    node->right_child = right_child;
    node->gain = best_gain;
    node->value = 0.0;
    return node_index;
}

static bool xgb_fit_tree(
    hala_xgb_tree_t* tree,
    const double* X_data,
    const double* gradients,
    const double* hessians,
    int32_t n_features,
    const int32_t* sample_idx,
    int32_t sample_count,
    const int32_t* feature_ids,
    int32_t feature_count,
    int32_t max_depth,
    double reg_lambda,
    double reg_alpha,
    double gamma,
    double min_child_weight)
{
    if (!tree || !X_data || !gradients || !hessians ||
        !sample_idx || sample_count < 1 || n_features < 1 ||
        !feature_ids || feature_count < 1) {
        return false;
    }

    hala_xgb_build_context_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.X_data = X_data;
    ctx.gradients = gradients;
    ctx.hessians = hessians;
    ctx.n_features = n_features;
    ctx.feature_ids = feature_ids;
    ctx.feature_count = feature_count;
    ctx.max_depth = (max_depth > 0) ? max_depth : 1;
    ctx.reg_lambda = reg_lambda;
    ctx.reg_alpha = reg_alpha;
    ctx.gamma = gamma;
    ctx.min_child_weight = (min_child_weight > 0.0) ? min_child_weight : 1.0;

    xgb_tree_clear(tree);
    if (!xgb_tree_reserve_nodes(tree, xgb_tree_capacity_hint(sample_count))) {
        return false;
    }

    double sum_grad = 0.0;
    double sum_hess = 0.0;
    for (int32_t i = 0; i < sample_count; i++) {
        int32_t sample = sample_idx[i];
        sum_grad += gradients[sample];
        sum_hess += hessians[sample];
    }
    if (sum_hess < 1e-15) sum_hess = 1e-15;

    return xgb_build_node_recursive(
        tree, &ctx, sample_idx, sample_count, 0, sum_grad, sum_hess) == 0;
}

static void xgb_release_fitted_state(hala_xgboost_t* xgb)
{
    if (!xgb) return;

    if (xgb->trees) {
        int32_t total = (xgb->n_classes > 2)
            ? xgb->n_trees * xgb->n_classes
            : xgb->n_trees;
        for (int32_t i = 0; i < total; i++) {
            xgb_tree_clear(&xgb->trees[i]);
        }
        hala_free(xgb->trees);
        xgb->trees = NULL;
    }

    hala_free(xgb->initial_predictions);
    hala_free(xgb->loss_history);
    xgb->initial_predictions = NULL;
    xgb->loss_history = NULL;
    xgb->loss_history_len = 0;
    xgb->initial_prediction = 0.0;
}

static double xgb_compute_regression_loss(
    const double* predictions,
    const double* y_data,
    int64_t n)
{
    double mse = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double error = y_data[i] - predictions[i];
        mse += error * error;
    }
    return mse / (double)n;
}

static double xgb_compute_binary_log_loss(
    const double* scores,
    const double* y_data,
    int64_t n)
{
    double loss = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double p = ens_sigmoid(scores[i]);
        if (p < 1e-15) p = 1e-15;
        if (p > 1.0 - 1e-15) p = 1.0 - 1e-15;
        loss -= y_data[i] * log(p) + (1.0 - y_data[i]) * log(1.0 - p);
    }
    return loss / (double)n;
}

static double xgb_compute_multiclass_log_loss(
    const double* probabilities,
    const double* y_data,
    int64_t n,
    int32_t n_classes)
{
    double loss = 0.0;
    for (int64_t i = 0; i < n; i++) {
        int32_t cls = (int32_t)(y_data[i] + 0.5);
        if (cls < 0 || cls >= n_classes) continue;
        double p = probabilities[i * n_classes + cls];
        if (p < 1e-15) p = 1e-15;
        loss -= log(p);
    }
    return loss / (double)n;
}

static int32_t xgb_count_fitted_trees(const hala_xgboost_t* xgb)
{
    if (!xgb || !xgb->trees) return 0;
    int32_t total = (xgb->n_classes > 2)
        ? xgb->n_trees * xgb->n_classes
        : xgb->n_trees;
    int32_t count = 0;
    for (int32_t i = 0; i < total; i++) {
        if (xgb->trees[i].nodes && xgb->trees[i].num_nodes > 0) count++;
    }
    return count;
}

hala_xgboost_t* hala_xgb_create(
    hala_tree_type_t type,
    int32_t n_trees,
    int32_t max_depth,
    double learning_rate,
    double reg_lambda,
    double reg_alpha,
    double gamma,
    double subsample,
    double colsample_bytree,
    int32_t min_child_weight)
{
    if (n_trees < 1) return NULL;

    hala_xgboost_t* xgb = (hala_xgboost_t*)hala_calloc(1, sizeof(hala_xgboost_t));
    if (!xgb) return NULL;

    xgb->type = type;
    xgb->n_trees = n_trees;
    xgb->max_depth = (max_depth > 0) ? max_depth : 6;
    xgb->learning_rate = (learning_rate > 0.0) ? learning_rate : 0.3;
    xgb->reg_lambda = (reg_lambda >= 0.0) ? reg_lambda : 1.0;
    xgb->reg_alpha = (reg_alpha >= 0.0) ? reg_alpha : 0.0;
    xgb->gamma = (gamma >= 0.0) ? gamma : 0.0;
    xgb->subsample = (subsample > 0.0 && subsample <= 1.0) ? subsample : 1.0;
    xgb->colsample_bytree = (colsample_bytree > 0.0 && colsample_bytree <= 1.0)
        ? colsample_bytree : 1.0;
    xgb->min_child_weight = (min_child_weight > 0) ? min_child_weight : 1;
    return xgb;
}

void hala_xgb_fit(
    hala_xgboost_t* xgb,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes)
{
    if (!xgb || !X || !y) return;
    if (X->ndim != 2 || y->ndim != 1) return;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n < 1 || p < 1 || y->shape[0] != n) return;

    xgb_release_fitted_state(xgb);

    xgb->n_features = (int32_t)p;
    xgb->n_classes = n_classes;

    double* X_data = ens_array_to_f64(X);
    double* y_data = ens_array_to_f64(y);
    if (!X_data || !y_data) {
        hala_free(X_data);
        hala_free(y_data);
        return;
    }

    int32_t total_trees = (n_classes > 2) ? xgb->n_trees * n_classes : xgb->n_trees;
    xgb->trees = (hala_xgb_tree_t*)hala_calloc((size_t)total_trees, sizeof(hala_xgb_tree_t));
    xgb->loss_history = (double*)hala_alloc((size_t)xgb->n_trees * sizeof(double));
    if (!xgb->trees || !xgb->loss_history) {
        hala_free(X_data);
        hala_free(y_data);
        xgb_release_fitted_state(xgb);
        return;
    }

    int32_t* sample_idx = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
    int32_t* feature_ids = (int32_t*)hala_alloc((size_t)p * sizeof(int32_t));
    if (!sample_idx || !feature_ids) {
        hala_free(X_data);
        hala_free(y_data);
        hala_free(sample_idx);
        hala_free(feature_ids);
        xgb_release_fitted_state(xgb);
        return;
    }

    uint64_t rng = 0x9E3779B97F4A7C15ULL;
    int32_t feature_count = xgb_feature_subset_count((int32_t)p, xgb->colsample_bytree);

    if (n_classes <= 2) {
        double* scores = (double*)hala_alloc((size_t)n * sizeof(double));
        double* gradients = (double*)hala_alloc((size_t)n * sizeof(double));
        double* hessians = (double*)hala_alloc((size_t)n * sizeof(double));
        if (!scores || !gradients || !hessians) {
            hala_free(X_data);
            hala_free(y_data);
            hala_free(sample_idx);
            hala_free(feature_ids);
            hala_free(scores);
            hala_free(gradients);
            hala_free(hessians);
            xgb_release_fitted_state(xgb);
            return;
        }

        if (n_classes == 2) {
            double positives = 0.0;
            for (int64_t i = 0; i < n; i++) positives += y_data[i];
            double mean = positives / (double)n;
            if (mean < 1e-7) mean = 1e-7;
            if (mean > 1.0 - 1e-7) mean = 1.0 - 1e-7;
            xgb->initial_prediction = log(mean / (1.0 - mean));
        } else {
            double sum = 0.0;
            for (int64_t i = 0; i < n; i++) sum += y_data[i];
            xgb->initial_prediction = sum / (double)n;
        }

        for (int64_t i = 0; i < n; i++) scores[i] = xgb->initial_prediction;

        for (int32_t t = 0; t < xgb->n_trees; t++) {
            if (n_classes == 2) {
                for (int64_t i = 0; i < n; i++) {
                    double prob = ens_sigmoid(scores[i]);
                    gradients[i] = prob - y_data[i];
                    hessians[i] = prob * (1.0 - prob);
                    if (hessians[i] < 1e-12) hessians[i] = 1e-12;
                }
            } else {
                for (int64_t i = 0; i < n; i++) {
                    gradients[i] = scores[i] - y_data[i];
                    hessians[i] = 1.0;
                }
            }

            int32_t sub_n;
            if (xgb->subsample < 1.0 - 1e-9) {
                sub_n = subsample_indices(sample_idx, (int32_t)n, xgb->subsample, &rng);
            } else {
                sub_n = (int32_t)n;
                for (int32_t i = 0; i < sub_n; i++) sample_idx[i] = i;
            }

            select_features(feature_ids, (int32_t)p, feature_count, &rng);
            if (xgb_fit_tree(
                    &xgb->trees[t],
                    X_data,
                    gradients,
                    hessians,
                    (int32_t)p,
                    sample_idx,
                    sub_n,
                    feature_ids,
                    feature_count,
                    xgb->max_depth,
                    xgb->reg_lambda,
                    xgb->reg_alpha,
                    xgb->gamma,
                    (double)xgb->min_child_weight)) {
                for (int64_t i = 0; i < n; i++) {
                    scores[i] += xgb->learning_rate * xgb_tree_predict_one(
                        &xgb->trees[t], X_data + i * p, (int32_t)p);
                }
            }

            xgb->loss_history[t] = (n_classes == 2)
                ? xgb_compute_binary_log_loss(scores, y_data, n)
                : xgb_compute_regression_loss(scores, y_data, n);
        }

        xgb->loss_history_len = xgb->n_trees;
        hala_free(scores);
        hala_free(gradients);
        hala_free(hessians);
    } else {
        int32_t K = n_classes;
        xgb->initial_predictions = (double*)hala_calloc((size_t)K, sizeof(double));
        double* scores = (double*)hala_alloc((size_t)(n * K) * sizeof(double));
        double* probabilities = (double*)hala_alloc((size_t)(n * K) * sizeof(double));
        double* gradients = (double*)hala_alloc((size_t)n * sizeof(double));
        double* hessians = (double*)hala_alloc((size_t)n * sizeof(double));
        if (!xgb->initial_predictions || !scores || !probabilities ||
            !gradients || !hessians) {
            hala_free(X_data);
            hala_free(y_data);
            hala_free(sample_idx);
            hala_free(feature_ids);
            hala_free(scores);
            hala_free(probabilities);
            hala_free(gradients);
            hala_free(hessians);
            xgb_release_fitted_state(xgb);
            return;
        }

        double* class_counts = (double*)hala_calloc((size_t)K, sizeof(double));
        if (!class_counts) {
            hala_free(X_data);
            hala_free(y_data);
            hala_free(sample_idx);
            hala_free(feature_ids);
            hala_free(scores);
            hala_free(probabilities);
            hala_free(gradients);
            hala_free(hessians);
            xgb_release_fitted_state(xgb);
            return;
        }

        for (int64_t i = 0; i < n; i++) {
            int32_t cls = (int32_t)(y_data[i] + 0.5);
            if (cls >= 0 && cls < K) class_counts[cls] += 1.0;
        }
        for (int32_t c = 0; c < K; c++) {
            double freq = class_counts[c] / (double)n;
            if (freq < 1e-7) freq = 1e-7;
            xgb->initial_predictions[c] = log(freq);
        }
        hala_free(class_counts);

        for (int64_t i = 0; i < n; i++) {
            for (int32_t c = 0; c < K; c++) {
                scores[i * K + c] = xgb->initial_predictions[c];
            }
        }

        for (int32_t t = 0; t < xgb->n_trees; t++) {
            for (int64_t i = 0; i < n; i++) {
                double* row = probabilities + i * K;
                memcpy(row, scores + i * K, (size_t)K * sizeof(double));
                ens_softmax(row, K);
            }

            for (int32_t c = 0; c < K; c++) {
                for (int64_t i = 0; i < n; i++) {
                    double prob = probabilities[i * K + c];
                    int32_t target = ((int32_t)(y_data[i] + 0.5) == c) ? 1 : 0;
                    gradients[i] = prob - (double)target;
                    hessians[i] = prob * (1.0 - prob);
                    if (hessians[i] < 1e-12) hessians[i] = 1e-12;
                }

                int32_t sub_n;
                if (xgb->subsample < 1.0 - 1e-9) {
                    sub_n = subsample_indices(sample_idx, (int32_t)n, xgb->subsample, &rng);
                } else {
                    sub_n = (int32_t)n;
                    for (int32_t i = 0; i < sub_n; i++) sample_idx[i] = i;
                }

                select_features(feature_ids, (int32_t)p, feature_count, &rng);

                int32_t tree_index = t * K + c;
                if (xgb_fit_tree(
                        &xgb->trees[tree_index],
                        X_data,
                        gradients,
                        hessians,
                        (int32_t)p,
                        sample_idx,
                        sub_n,
                        feature_ids,
                        feature_count,
                        xgb->max_depth,
                        xgb->reg_lambda,
                        xgb->reg_alpha,
                        xgb->gamma,
                        (double)xgb->min_child_weight)) {
                    for (int64_t i = 0; i < n; i++) {
                        scores[i * K + c] += xgb->learning_rate * xgb_tree_predict_one(
                        &xgb->trees[tree_index], X_data + i * p, (int32_t)p);
                    }
                }
            }

            for (int64_t i = 0; i < n; i++) {
                double* row = probabilities + i * K;
                memcpy(row, scores + i * K, (size_t)K * sizeof(double));
                ens_softmax(row, K);
            }
            xgb->loss_history[t] = xgb_compute_multiclass_log_loss(
                probabilities, y_data, n, K);
        }

        xgb->loss_history_len = xgb->n_trees;
        hala_free(scores);
        hala_free(probabilities);
        hala_free(gradients);
        hala_free(hessians);
    }

    hala_free(sample_idx);
    hala_free(feature_ids);
    hala_free(X_data);
    hala_free(y_data);
}

hala_array_t* hala_xgb_predict(
    const hala_xgboost_t* xgb,
    const hala_array_t* X)
{
    if (!xgb || !xgb->trees || !X || X->ndim != 2) return NULL;
    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (p != xgb->n_features) return NULL;

    double* X_data = ens_array_to_f64(X);
    if (!X_data) return NULL;

    int64_t shape[1] = { n };
    hala_array_t* out = hala_array_empty(1, shape, HALA_F64);
    if (!out) {
        hala_free(X_data);
        return NULL;
    }
    double* dst = (double*)out->data;

    if (xgb->n_classes <= 2) {
        for (int64_t i = 0; i < n; i++) {
            const double* x_row = X_data + i * p;
            double score = xgb->initial_prediction;
            for (int32_t t = 0; t < xgb->n_trees; t++) {
                if (!xgb->trees[t].nodes || xgb->trees[t].num_nodes < 1) continue;
                score += xgb->learning_rate * xgb_tree_predict_one(
                    &xgb->trees[t], x_row, (int32_t)p);
            }
            dst[i] = (xgb->n_classes == 2)
                ? ((ens_sigmoid(score) >= 0.5) ? 1.0 : 0.0)
                : score;
        }
    } else {
        int32_t K = xgb->n_classes;
        double* scores = (double*)hala_alloc((size_t)K * sizeof(double));
        if (!scores) {
            hala_free(X_data);
            hala_array_decref(out);
            return NULL;
        }

        for (int64_t i = 0; i < n; i++) {
            const double* x_row = X_data + i * p;
            for (int32_t c = 0; c < K; c++) {
                scores[c] = xgb->initial_predictions ? xgb->initial_predictions[c] : 0.0;
            }
            for (int32_t t = 0; t < xgb->n_trees; t++) {
                for (int32_t c = 0; c < K; c++) {
                    int32_t tree_index = t * K + c;
                    if (!xgb->trees[tree_index].nodes ||
                        xgb->trees[tree_index].num_nodes < 1) {
                        continue;
                    }
                    scores[c] += xgb->learning_rate * xgb_tree_predict_one(
                        &xgb->trees[tree_index], x_row, (int32_t)p);
                }
            }

            int32_t best = 0;
            for (int32_t c = 1; c < K; c++) {
                if (scores[c] > scores[best]) best = c;
            }
            dst[i] = (double)best;
        }

        hala_free(scores);
    }

    hala_free(X_data);
    return out;
}

hala_array_t* hala_xgb_predict_proba(
    const hala_xgboost_t* xgb,
    const hala_array_t* X)
{
    if (!xgb || !xgb->trees || !X || X->ndim != 2) return NULL;
    if (xgb->n_classes < 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (p != xgb->n_features) return NULL;

    double* X_data = ens_array_to_f64(X);
    if (!X_data) return NULL;

    if (xgb->n_classes == 2) {
        int64_t shape[1] = { n };
        hala_array_t* out = hala_array_empty(1, shape, HALA_F64);
        if (!out) {
            hala_free(X_data);
            return NULL;
        }
        double* dst = (double*)out->data;

        for (int64_t i = 0; i < n; i++) {
            const double* x_row = X_data + i * p;
            double score = xgb->initial_prediction;
            for (int32_t t = 0; t < xgb->n_trees; t++) {
                if (!xgb->trees[t].nodes || xgb->trees[t].num_nodes < 1) continue;
                score += xgb->learning_rate * xgb_tree_predict_one(
                    &xgb->trees[t], x_row, (int32_t)p);
            }
            dst[i] = ens_sigmoid(score);
        }

        hala_free(X_data);
        return out;
    } else {
        int32_t K = xgb->n_classes;
        int64_t shape[2] = { n, K };
        hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
        if (!out) {
            hala_free(X_data);
            return NULL;
        }
        double* dst = (double*)out->data;

        for (int64_t i = 0; i < n; i++) {
            const double* x_row = X_data + i * p;
            double* row = dst + i * K;
            for (int32_t c = 0; c < K; c++) {
                row[c] = xgb->initial_predictions ? xgb->initial_predictions[c] : 0.0;
            }
            for (int32_t t = 0; t < xgb->n_trees; t++) {
                for (int32_t c = 0; c < K; c++) {
                    int32_t tree_index = t * K + c;
                    if (!xgb->trees[tree_index].nodes ||
                        xgb->trees[tree_index].num_nodes < 1) {
                        continue;
                    }
                    row[c] += xgb->learning_rate * xgb_tree_predict_one(
                        &xgb->trees[tree_index], x_row, (int32_t)p);
                }
            }
            ens_softmax(row, K);
        }

        hala_free(X_data);
        return out;
    }
}

hala_array_t* hala_xgb_feature_importance(const hala_xgboost_t* xgb)
{
    if (!xgb || !xgb->trees || xgb->n_features < 1) return NULL;

    int64_t shape[1] = { xgb->n_features };
    hala_array_t* out = hala_array_zeros(1, shape, HALA_F64);
    if (!out) return NULL;

    double* importances = (double*)out->data;
    int32_t total = (xgb->n_classes > 2)
        ? xgb->n_trees * xgb->n_classes
        : xgb->n_trees;

    for (int32_t t = 0; t < total; t++) {
        const hala_xgb_tree_t* tree = &xgb->trees[t];
        if (!tree->nodes || tree->num_nodes < 1) continue;
        for (int32_t nidx = 0; nidx < tree->num_nodes; nidx++) {
            const hala_xgb_node_t* node = &tree->nodes[nidx];
            if (node->feature_idx >= 0 && node->feature_idx < xgb->n_features &&
                node->gain > 0.0) {
                importances[node->feature_idx] += node->gain;
            }
        }
    }

    double total_gain = 0.0;
    for (int32_t i = 0; i < xgb->n_features; i++) total_gain += importances[i];
    if (total_gain > 1e-15) {
        for (int32_t i = 0; i < xgb->n_features; i++) importances[i] /= total_gain;
    }

    return out;
}

void hala_xgb_destroy(hala_xgboost_t* xgb)
{
    if (!xgb) return;
    xgb_release_fitted_state(xgb);
    hala_free(xgb);
}

/* ================================================================== */
/*  Frozen Object 3: Ensemble State Snapshot                           */
/* ================================================================== */

static int32_t rf_count_fitted_trees(const hala_random_forest_t* rf)
{
    if (!rf || !rf->trees) return 0;
    int32_t count = 0;
    for (int32_t i = 0; i < rf->n_trees; i++) {
        if (rf->trees[i]) count++;
    }
    return count;
}

static int32_t gbdt_count_fitted_trees(const hala_gbdt_t* gbdt)
{
    if (!gbdt || !gbdt->trees) return 0;
    int32_t total = (gbdt->n_classes > 2)
        ? gbdt->trees_per_class * gbdt->n_classes
        : gbdt->trees_per_class;
    int32_t count = 0;
    for (int32_t i = 0; i < total; i++) {
        if (gbdt->trees[i]) count++;
    }
    return count;
}

static bool ensemble_snapshot_copy_loss_history(
    hala_ensemble_snapshot_t* snap,
    const double* history,
    int32_t history_len)
{
    if (!snap) return false;

    snap->loss_history_len = history_len;
    snap->best_iteration = -1;
    snap->best_loss = 0.0;

    if (!history || history_len < 1) {
        snap->train_loss_history = NULL;
        return true;
    }

    snap->train_loss_history = (double*)hala_alloc((size_t)history_len * sizeof(double));
    if (!snap->train_loss_history) return false;

    memcpy(snap->train_loss_history, history, (size_t)history_len * sizeof(double));
    snap->best_loss = snap->train_loss_history[0];
    snap->best_iteration = 0;
    for (int32_t i = 1; i < history_len; i++) {
        if (snap->train_loss_history[i] < snap->best_loss) {
            snap->best_loss = snap->train_loss_history[i];
            snap->best_iteration = i;
        }
    }
    return true;
}

hala_ensemble_snapshot_t* hala_ensemble_snapshot(
    const void* model,
    const char* model_type)
{
    if (!model || !model_type) return NULL;

    hala_ensemble_snapshot_t* snap = (hala_ensemble_snapshot_t*)hala_calloc(
        1, sizeof(hala_ensemble_snapshot_t));
    if (!snap) return NULL;

    if (strcmp(model_type, "rf") == 0) {
        const hala_random_forest_t* rf = (const hala_random_forest_t*)model;
        snap->n_trees_fitted = rf_count_fitted_trees(rf);
        if (!ensemble_snapshot_copy_loss_history(snap, NULL, 0)) {
            hala_free(snap);
            return NULL;
        }
    } else if (strcmp(model_type, "gbdt") == 0) {
        const hala_gbdt_t* gbdt = (const hala_gbdt_t*)model;
        snap->n_trees_fitted = gbdt_count_fitted_trees(gbdt);
        if (!ensemble_snapshot_copy_loss_history(
                snap, gbdt->loss_history, gbdt->loss_history_len)) {
            hala_free(snap);
            return NULL;
        }
    } else if (strcmp(model_type, "xgb") == 0) {
        const hala_xgboost_t* xgb = (const hala_xgboost_t*)model;
        snap->n_trees_fitted = xgb_count_fitted_trees(xgb);
        if (!ensemble_snapshot_copy_loss_history(
                snap, xgb->loss_history, xgb->loss_history_len)) {
            hala_free(snap);
            return NULL;
        }
    } else {
        hala_free(snap);
        return NULL;
    }

    return snap;
}

void hala_ensemble_snapshot_destroy(hala_ensemble_snapshot_t* snap)
{
    if (!snap) return;
    hala_free(snap->train_loss_history);
    hala_free(snap);
}

/* ================================================================== */
/*  Frozen Object 4: Feature Contribution Report                       */
/* ================================================================== */

hala_feature_report_t* hala_feature_report_create(
    const double* importances,
    int32_t n_features)
{
    if (!importances || n_features < 1) return NULL;

    hala_feature_report_t* report = (hala_feature_report_t*)hala_calloc(
        1, sizeof(hala_feature_report_t));
    if (!report) return NULL;

    report->n_features = n_features;
    report->importances = (double*)hala_alloc((size_t)n_features * sizeof(double));
    report->feature_ranks = (int32_t*)hala_alloc((size_t)n_features * sizeof(int32_t));
    report->cumulative_importance = (double*)hala_alloc((size_t)n_features * sizeof(double));
    if (!report->importances || !report->feature_ranks || !report->cumulative_importance) {
        hala_feature_report_destroy(report);
        return NULL;
    }

    memcpy(report->importances, importances, (size_t)n_features * sizeof(double));

    hala_feature_rank_item_t* order = (hala_feature_rank_item_t*)hala_alloc(
        (size_t)n_features * sizeof(hala_feature_rank_item_t));
    if (!order) {
        hala_feature_report_destroy(report);
        return NULL;
    }

    double total = 0.0;
    for (int32_t i = 0; i < n_features; i++) {
        order[i].index = i;
        order[i].value = report->importances[i];
        if (order[i].value > 0.0) total += order[i].value;
    }
    qsort(order, (size_t)n_features, sizeof(hala_feature_rank_item_t), feature_rank_compare_desc);

    double cumulative = 0.0;
    for (int32_t rank = 0; rank < n_features; rank++) {
        int32_t feature = order[rank].index;
        report->feature_ranks[feature] = rank;
        if (order[rank].value > 0.0) cumulative += order[rank].value;
        report->cumulative_importance[rank] = (total > 1e-15) ? (cumulative / total) : 0.0;
    }

    hala_free(order);
    return report;
}

void hala_feature_report_print(const hala_feature_report_t* report)
{
    if (!report || report->n_features < 1 ||
        !report->importances || !report->feature_ranks ||
        !report->cumulative_importance) {
        return;
    }

    int32_t* ordered_features = (int32_t*)hala_alloc(
        (size_t)report->n_features * sizeof(int32_t));
    if (!ordered_features) return;

    for (int32_t feature = 0; feature < report->n_features; feature++) {
        int32_t rank = report->feature_ranks[feature];
        if (rank >= 0 && rank < report->n_features) {
            ordered_features[rank] = feature;
        }
    }

    printf("Feature report (%d features)\n", report->n_features);
    for (int32_t rank = 0; rank < report->n_features; rank++) {
        int32_t feature = ordered_features[rank];
        printf(
            "  rank=%d feature=%d importance=%.6f cumulative=%.6f\n",
            rank,
            feature,
            report->importances[feature],
            report->cumulative_importance[rank]);
    }

    hala_free(ordered_features);
}

void hala_feature_report_destroy(hala_feature_report_t* report)
{
    if (!report) return;
    hala_free(report->importances);
    hala_free(report->feature_ranks);
    hala_free(report->cumulative_importance);
    hala_free(report);
}
