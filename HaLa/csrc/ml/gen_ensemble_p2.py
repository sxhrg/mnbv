#!/usr/bin/env python3
"""Append GBDT implementation to hala_ensemble.c"""

OUT = r"f:\xunlie\xunlie\backstage-master\HaLa\csrc\ml\hala_ensemble.c"

code = r"""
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
"""

with open(OUT, "a", encoding="utf-8", newline="\n") as f:
    f.write(code)
print("Part 2 (GBDT) appended OK")
