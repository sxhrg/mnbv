/**
 * hala_loss_functions.c - Implementation of Loss Functions
 *
 * Implements modern loss functions for deep learning:
 *   - Cross Entropy (binary, multiclass, weighted)
 *   - MSE / MAE / Huber
 *   - Focal Loss
 *   - Contrastive Loss
 *   - Triplet Loss
 *
 * Copyright (c) HaLa Project
 */

#include "hala_loss_functions.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ================================================================== */
/*  Helper Functions                                                   */
/* ================================================================== */

static float safe_log(float x) {
    return logf(fmaxf(x, 1e-10f));
}

static hala_tensor_t* reduce_loss(hala_tensor_t* loss, hala_reduction_t reduction) {
    if (!loss) return NULL;

    if (reduction == HALA_REDUCTION_NONE) {
        return loss;
    }

    float* data = (float*)loss->data->data;
    size_t size = 1;
    for (int32_t i = 0; i < loss->ndim; i++) {
        size *= loss->shape[i];
    }

    float result = 0.0f;
    if (reduction == HALA_REDUCTION_SUM) {
        for (size_t i = 0; i < size; i++) {
            result += data[i];
        }
    } else if (reduction == HALA_REDUCTION_MEAN) {
        for (size_t i = 0; i < size; i++) {
            result += data[i];
        }
        result /= size;
    }

    // Create scalar tensor
    int32_t scalar_shape[] = {1};
    hala_tensor_t* output = hala_tensor_create(scalar_shape, 1, HALA_DTYPE_FLOAT32, loss->requires_grad);
    ((float*)output->data->data)[0] = result;

    hala_tensor_destroy(loss);
    return output;
}

/* ================================================================== */
/*  Binary Cross Entropy                                               */
/* ================================================================== */

hala_tensor_t* hala_binary_cross_entropy(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;
    float* weight_data = weight ? (float*)weight->data->data : NULL;

    for (size_t i = 0; i < size; i++) {
        float p = in_data[i];
        float y = tgt_data[i];
        float l = -(y * safe_log(p) + (1.0f - y) * safe_log(1.0f - p));

        if (weight_data) {
            l *= weight_data[i];
        }

        loss_data[i] = l;
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_binary_cross_entropy_with_logits(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_tensor_t* pos_weight,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;
    float* weight_data = weight ? (float*)weight->data->data : NULL;
    float* pos_weight_data = pos_weight ? (float*)pos_weight->data->data : NULL;

    for (size_t i = 0; i < size; i++) {
        float x = in_data[i];
        float y = tgt_data[i];

        // Numerically stable BCE with logits
        float max_val = fmaxf(0.0f, x);
        float l = max_val - x * y + safe_log(expf(-max_val) + expf(-x - max_val));

        if (pos_weight_data && y > 0.5f) {
            l *= pos_weight_data[0];
        }

        if (weight_data) {
            l *= weight_data[i];
        }

        loss_data[i] = l;
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  Cross Entropy Loss                                                 */
/* ================================================================== */

hala_tensor_t* hala_cross_entropy(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_reduction_t reduction,
    int32_t ignore_index
) {
    if (!input || !target) return NULL;

    // Input: [batch_size, num_classes]
    // Target: [batch_size] (class indices)

    int32_t batch_size = input->shape[0];
    int32_t num_classes = input->shape[1];

    int32_t loss_shape[] = {batch_size};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 1, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    int32_t* tgt_data = (int32_t*)target->data->data;
    float* loss_data = (float*)loss->data->data;
    float* weight_data = weight ? (float*)weight->data->data : NULL;

    for (int32_t b = 0; b < batch_size; b++) {
        int32_t target_class = tgt_data[b];

        if (target_class == ignore_index) {
            loss_data[b] = 0.0f;
            continue;
        }

        // Compute log_softmax
        float max_val = -INFINITY;
        for (int32_t c = 0; c < num_classes; c++) {
            float val = in_data[b * num_classes + c];
            if (val > max_val) max_val = val;
        }

        float sum_exp = 0.0f;
        for (int32_t c = 0; c < num_classes; c++) {
            sum_exp += expf(in_data[b * num_classes + c] - max_val);
        }

        float log_sum_exp = max_val + safe_log(sum_exp);
        float log_prob = in_data[b * num_classes + target_class] - log_sum_exp;

        float l = -log_prob;

        if (weight_data && target_class >= 0 && target_class < num_classes) {
            l *= weight_data[target_class];
        }

        loss_data[b] = l;
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_nll_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_reduction_t reduction,
    int32_t ignore_index
) {
    if (!input || !target) return NULL;

    int32_t batch_size = input->shape[0];
    int32_t num_classes = input->shape[1];

    int32_t loss_shape[] = {batch_size};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 1, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    int32_t* tgt_data = (int32_t*)target->data->data;
    float* loss_data = (float*)loss->data->data;
    float* weight_data = weight ? (float*)weight->data->data : NULL;

    for (int32_t b = 0; b < batch_size; b++) {
        int32_t target_class = tgt_data[b];

        if (target_class == ignore_index) {
            loss_data[b] = 0.0f;
            continue;
        }

        float l = -in_data[b * num_classes + target_class];

        if (weight_data && target_class >= 0 && target_class < num_classes) {
            l *= weight_data[target_class];
        }

        loss_data[b] = l;
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  Regression Losses                                                  */
/* ================================================================== */

hala_tensor_t* hala_mse_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (size_t i = 0; i < size; i++) {
        float diff = in_data[i] - tgt_data[i];
        loss_data[i] = diff * diff;
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_mae_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (size_t i = 0; i < size; i++) {
        loss_data[i] = fabsf(in_data[i] - tgt_data[i]);
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_smooth_l1_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double beta,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (size_t i = 0; i < size; i++) {
        float diff = fabsf(in_data[i] - tgt_data[i]);
        if (diff < beta) {
            loss_data[i] = 0.5f * diff * diff / beta;
        } else {
            loss_data[i] = diff - 0.5f * beta;
        }
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_huber_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double delta,
    hala_reduction_t reduction
) {
    return hala_smooth_l1_loss(input, target, delta, reduction);
}

/* ================================================================== */
/*  Focal Loss                                                         */
/* ================================================================== */

hala_tensor_t* hala_focal_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* alpha,
    double gamma,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    int32_t batch_size = input->shape[0];
    int32_t num_classes = input->shape[1];

    int32_t loss_shape[] = {batch_size};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 1, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    int32_t* tgt_data = (int32_t*)target->data->data;
    float* loss_data = (float*)loss->data->data;
    float* alpha_data = alpha ? (float*)alpha->data->data : NULL;

    for (int32_t b = 0; b < batch_size; b++) {
        int32_t target_class = tgt_data[b];

        // Compute softmax
        float max_val = -INFINITY;
        for (int32_t c = 0; c < num_classes; c++) {
            float val = in_data[b * num_classes + c];
            if (val > max_val) max_val = val;
        }

        float sum_exp = 0.0f;
        for (int32_t c = 0; c < num_classes; c++) {
            sum_exp += expf(in_data[b * num_classes + c] - max_val);
        }

        float p_t = expf(in_data[b * num_classes + target_class] - max_val) / sum_exp;
        float log_p_t = safe_log(p_t);

        // Focal loss: -alpha * (1 - p_t)^gamma * log(p_t)
        float focal_weight = powf(1.0f - p_t, gamma);
        float l = -focal_weight * log_p_t;

        if (alpha_data && target_class >= 0 && target_class < num_classes) {
            l *= alpha_data[target_class];
        }

        loss_data[b] = l;
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_binary_focal_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double alpha,
    double gamma,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (size_t i = 0; i < size; i++) {
        float x = in_data[i];
        float y = tgt_data[i];

        // Compute probability
        float p = 1.0f / (1.0f + expf(-x));
        float p_t = (y > 0.5f) ? p : (1.0f - p);

        // Focal loss
        float focal_weight = powf(1.0f - p_t, gamma);
        float ce = (y > 0.5f) ? -safe_log(p) : -safe_log(1.0f - p);

        loss_data[i] = alpha * focal_weight * ce;
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  Contrastive Learning Losses                                        */
/* ================================================================== */

hala_tensor_t* hala_contrastive_loss(
    hala_tensor_t* x1,
    hala_tensor_t* x2,
    hala_tensor_t* target,
    double margin,
    hala_reduction_t reduction
) {
    if (!x1 || !x2 || !target) return NULL;

    int32_t batch_size = x1->shape[0];
    int32_t embedding_dim = x1->shape[1];

    int32_t loss_shape[] = {batch_size};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 1, HALA_DTYPE_FLOAT32, x1->requires_grad);

    float* x1_data = (float*)x1->data->data;
    float* x2_data = (float*)x2->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (int32_t b = 0; b < batch_size; b++) {
        // Compute Euclidean distance
        float dist_sq = 0.0f;
        for (int32_t d = 0; d < embedding_dim; d++) {
            float diff = x1_data[b * embedding_dim + d] - x2_data[b * embedding_dim + d];
            dist_sq += diff * diff;
        }
        float dist = sqrtf(dist_sq);

        // Contrastive loss
        float y = tgt_data[b];
        if (y > 0.5f) {
            // Similar pair
            loss_data[b] = 0.5f * dist_sq;
        } else {
            // Dissimilar pair
            loss_data[b] = 0.5f * fmaxf(0.0f, margin - dist) * fmaxf(0.0f, margin - dist);
        }
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_triplet_loss(
    hala_tensor_t* anchor,
    hala_tensor_t* positive,
    hala_tensor_t* negative,
    double margin,
    double p,
    hala_reduction_t reduction
) {
    if (!anchor || !positive || !negative) return NULL;

    int32_t batch_size = anchor->shape[0];
    int32_t embedding_dim = anchor->shape[1];

    int32_t loss_shape[] = {batch_size};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 1, HALA_DTYPE_FLOAT32, anchor->requires_grad);

    float* anc_data = (float*)anchor->data->data;
    float* pos_data = (float*)positive->data->data;
    float* neg_data = (float*)negative->data->data;
    float* loss_data = (float*)loss->data->data;

    for (int32_t b = 0; b < batch_size; b++) {
        // Compute distance to positive
        float dist_pos = 0.0f;
        for (int32_t d = 0; d < embedding_dim; d++) {
            float diff = anc_data[b * embedding_dim + d] - pos_data[b * embedding_dim + d];
            if (p == 2.0) {
                dist_pos += diff * diff;
            } else {
                dist_pos += powf(fabsf(diff), p);
            }
        }
        dist_pos = powf(dist_pos, 1.0 / p);

        // Compute distance to negative
        float dist_neg = 0.0f;
        for (int32_t d = 0; d < embedding_dim; d++) {
            float diff = anc_data[b * embedding_dim + d] - neg_data[b * embedding_dim + d];
            if (p == 2.0) {
                dist_neg += diff * diff;
            } else {
                dist_neg += powf(fabsf(diff), p);
            }
        }
        dist_neg = powf(dist_neg, 1.0 / p);

        // Triplet loss
        loss_data[b] = fmaxf(0.0f, dist_pos - dist_neg + margin);
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  KL Divergence                                                      */
/* ================================================================== */

hala_tensor_t* hala_kl_div_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (size_t i = 0; i < size; i++) {
        // KL(P||Q) = P * (log(P) - log(Q))
        // Input is log(Q), target is P
        loss_data[i] = tgt_data[i] * (safe_log(tgt_data[i]) - in_data[i]);
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  Hinge Loss                                                         */
/* ================================================================== */

hala_tensor_t* hala_hinge_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) {
        size *= input->shape[i];
    }

    hala_tensor_t* loss = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (size_t i = 0; i < size; i++) {
        // Hinge loss: max(0, 1 - y * f(x))
        loss_data[i] = fmaxf(0.0f, 1.0f - tgt_data[i] * in_data[i]);
    }

    return reduce_loss(loss, reduction);
}

hala_tensor_t* hala_multiclass_hinge_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    int32_t batch_size = input->shape[0];
    int32_t num_classes = input->shape[1];

    int32_t loss_shape[] = {batch_size};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 1, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    int32_t* tgt_data = (int32_t*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (int32_t b = 0; b < batch_size; b++) {
        int32_t target_class = tgt_data[b];
        float target_score = in_data[b * num_classes + target_class];

        float max_margin = 0.0f;
        for (int32_t c = 0; c < num_classes; c++) {
            if (c != target_class) {
                float margin = fmaxf(0.0f, 1.0f + in_data[b * num_classes + c] - target_score);
                if (margin > max_margin) max_margin = margin;
            }
        }

        loss_data[b] = max_margin;
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  Cosine Embedding Loss                                              */
/* ================================================================== */

hala_tensor_t* hala_cosine_embedding_loss(
    hala_tensor_t* x1,
    hala_tensor_t* x2,
    hala_tensor_t* target,
    double margin,
    hala_reduction_t reduction
) {
    if (!x1 || !x2 || !target) return NULL;

    int32_t batch_size = x1->shape[0];
    int32_t embedding_dim = x1->shape[1];

    int32_t loss_shape[] = {batch_size};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 1, HALA_DTYPE_FLOAT32, x1->requires_grad);

    float* x1_data = (float*)x1->data->data;
    float* x2_data = (float*)x2->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (int32_t b = 0; b < batch_size; b++) {
        // Compute cosine similarity
        float dot = 0.0f;
        float norm1 = 0.0f;
        float norm2 = 0.0f;

        for (int32_t d = 0; d < embedding_dim; d++) {
            float v1 = x1_data[b * embedding_dim + d];
            float v2 = x2_data[b * embedding_dim + d];
            dot += v1 * v2;
            norm1 += v1 * v1;
            norm2 += v2 * v2;
        }

        float cos_sim = dot / (sqrtf(norm1) * sqrtf(norm2) + 1e-8f);

        float y = tgt_data[b];
        if (y > 0.5f) {
            // Similar pair
            loss_data[b] = 1.0f - cos_sim;
        } else {
            // Dissimilar pair
            loss_data[b] = fmaxf(0.0f, cos_sim - margin);
        }
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  Dice Loss                                                          */
/* ================================================================== */

hala_tensor_t* hala_dice_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double smooth,
    hala_reduction_t reduction
) {
    if (!input || !target) return NULL;

    // Input/Target: [batch, num_classes, H, W]
    int32_t batch_size = input->shape[0];
    int32_t num_classes = input->shape[1];
    int32_t spatial_size = 1;
    for (int32_t i = 2; i < input->ndim; i++) {
        spatial_size *= input->shape[i];
    }

    int32_t loss_shape[] = {batch_size, num_classes};
    hala_tensor_t* loss = hala_tensor_create(loss_shape, 2, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* tgt_data = (float*)target->data->data;
    float* loss_data = (float*)loss->data->data;

    for (int32_t b = 0; b < batch_size; b++) {
        for (int32_t c = 0; c < num_classes; c++) {
            float intersection = 0.0f;
            float sum_pred = 0.0f;
            float sum_target = 0.0f;

            for (int32_t s = 0; s < spatial_size; s++) {
                int32_t idx = (b * num_classes + c) * spatial_size + s;
                float pred = in_data[idx];
                float tgt = tgt_data[idx];

                intersection += pred * tgt;
                sum_pred += pred;
                sum_target += tgt;
            }

            float dice = (2.0f * intersection + smooth) / (sum_pred + sum_target + smooth);
            loss_data[b * num_classes + c] = 1.0f - dice;
        }
    }

    return reduce_loss(loss, reduction);
}

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

hala_tensor_t* hala_pairwise_distance(
    hala_tensor_t* x1,
    hala_tensor_t* x2,
    double p
) {
    if (!x1 || !x2) return NULL;

    int32_t n = x1->shape[0];
    int32_t m = x2->shape[0];
    int32_t d = x1->shape[1];

    int32_t out_shape[] = {n, m};
    hala_tensor_t* dist = hala_tensor_create(out_shape, 2, HALA_DTYPE_FLOAT32, false);

    float* x1_data = (float*)x1->data->data;
    float* x2_data = (float*)x2->data->data;
    float* dist_data = (float*)dist->data->data;

    for (int32_t i = 0; i < n; i++) {
        for (int32_t j = 0; j < m; j++) {
            float sum = 0.0f;
            for (int32_t k = 0; k < d; k++) {
                float diff = x1_data[i * d + k] - x2_data[j * d + k];
                if (p == 2.0) {
                    sum += diff * diff;
                } else {
                    sum += powf(fabsf(diff), p);
                }
            }
            dist_data[i * m + j] = powf(sum, 1.0 / p);
        }
    }

    return dist;
}

hala_tensor_t* hala_cosine_similarity(
    hala_tensor_t* x1,
    hala_tensor_t* x2
) {
    if (!x1 || !x2) return NULL;

    int32_t n = x1->shape[0];
    int32_t m = x2->shape[0];
    int32_t d = x1->shape[1];

    int32_t out_shape[] = {n, m};
    hala_tensor_t* sim = hala_tensor_create(out_shape, 2, HALA_DTYPE_FLOAT32, false);

    float* x1_data = (float*)x1->data->data;
    float* x2_data = (float*)x2->data->data;
    float* sim_data = (float*)sim->data->data;

    for (int32_t i = 0; i < n; i++) {
        for (int32_t j = 0; j < m; j++) {
            float dot = 0.0f;
            float norm1 = 0.0f;
            float norm2 = 0.0f;

            for (int32_t k = 0; k < d; k++) {
                float v1 = x1_data[i * d + k];
                float v2 = x2_data[j * d + k];
                dot += v1 * v2;
                norm1 += v1 * v1;
                norm2 += v2 * v2;
            }

            sim_data[i * m + j] = dot / (sqrtf(norm1) * sqrtf(norm2) + 1e-8f);
        }
    }

    return sim;
}

