/**
 * hala_loss_functions.h - Loss Functions for HaLa
 *
 * Implements modern loss functions for deep learning:
 *   - Cross Entropy (binary, multiclass, weighted)
 *   - MSE / MAE / Huber
 *   - Focal Loss
 *   - Contrastive Loss
 *   - Triplet Loss
 *   - KL Divergence
 *   - Hinge Loss
 *
 * All loss functions support:
 *   - Automatic differentiation via autograd
 *   - Reduction modes (mean, sum, none)
 *   - Class weights and sample weights
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_LOSS_FUNCTIONS_H
#define HALA_LOSS_FUNCTIONS_H

#include "../autograd/hala_autograd.h"
#include "../include/hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Loss Reduction Modes                                               */
/* ================================================================== */

typedef enum {
    HALA_REDUCTION_NONE = 0,    /* No reduction, return per-sample loss */
    HALA_REDUCTION_MEAN = 1,    /* Mean of all losses */
    HALA_REDUCTION_SUM = 2      /* Sum of all losses */
} hala_reduction_t;

/* ================================================================== */
/*  Cross Entropy Loss                                                 */
/* ================================================================== */

/**
 * Binary Cross Entropy Loss
 * L = -[y*log(p) + (1-y)*log(1-p)]
 *
 * @param input     Predicted probabilities [batch_size] or [batch_size, 1]
 * @param target    Ground truth labels [batch_size] (0 or 1)
 * @param weight    Sample weights [batch_size] or NULL
 * @param reduction Reduction mode
 * @return Loss tensor (scalar if reduction != NONE)
 */
HALA_EXPORT hala_tensor_t* hala_binary_cross_entropy(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_reduction_t reduction
);

/**
 * Binary Cross Entropy with Logits
 * Combines sigmoid and BCE for numerical stability
 *
 * @param input     Logits [batch_size] or [batch_size, 1]
 * @param target    Ground truth labels [batch_size] (0 or 1)
 * @param weight    Sample weights [batch_size] or NULL
 * @param pos_weight Positive class weight or NULL
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_binary_cross_entropy_with_logits(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_tensor_t* pos_weight,
    hala_reduction_t reduction
);

/**
 * Cross Entropy Loss (multiclass)
 * Combines log_softmax and NLL loss
 *
 * @param input     Logits [batch_size, num_classes]
 * @param target    Class indices [batch_size] (integer)
 * @param weight    Class weights [num_classes] or NULL
 * @param reduction Reduction mode
 * @param ignore_index Class index to ignore (e.g., padding), -1 to disable
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_cross_entropy(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_reduction_t reduction,
    int32_t ignore_index
);

/**
 * Negative Log Likelihood Loss
 * Expects log-probabilities as input
 *
 * @param input     Log probabilities [batch_size, num_classes]
 * @param target    Class indices [batch_size]
 * @param weight    Class weights [num_classes] or NULL
 * @param reduction Reduction mode
 * @param ignore_index Class index to ignore, -1 to disable
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_nll_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* weight,
    hala_reduction_t reduction,
    int32_t ignore_index
);

/* ================================================================== */
/*  Regression Losses                                                  */
/* ================================================================== */

/**
 * Mean Squared Error Loss
 * L = (input - target)^2
 *
 * @param input     Predictions [...]
 * @param target    Ground truth [...]
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_mse_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
);

/**
 * Mean Absolute Error Loss (L1 Loss)
 * L = |input - target|
 *
 * @param input     Predictions [...]
 * @param target    Ground truth [...]
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_mae_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
);

/**
 * Smooth L1 Loss (Huber Loss)
 * L = 0.5 * (input - target)^2  if |input - target| < beta
 *     beta * (|input - target| - 0.5 * beta)  otherwise
 *
 * @param input     Predictions [...]
 * @param target    Ground truth [...]
 * @param beta      Threshold for switching between L1 and L2
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_smooth_l1_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double beta,
    hala_reduction_t reduction
);

/**
 * Huber Loss
 * L = 0.5 * (input - target)^2  if |input - target| < delta
 *     delta * (|input - target| - 0.5 * delta)  otherwise
 *
 * @param input     Predictions [...]
 * @param target    Ground truth [...]
 * @param delta     Threshold parameter
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_huber_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double delta,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  Focal Loss                                                         */
/* ================================================================== */

/**
 * Focal Loss for addressing class imbalance
 * FL = -alpha * (1 - p_t)^gamma * log(p_t)
 *
 * @param input     Logits [batch_size, num_classes]
 * @param target    Class indices [batch_size]
 * @param alpha     Weighting factor [num_classes] or NULL
 * @param gamma     Focusing parameter (typically 2.0)
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_focal_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_tensor_t* alpha,
    double gamma,
    hala_reduction_t reduction
);

/**
 * Binary Focal Loss
 *
 * @param input     Logits [batch_size]
 * @param target    Binary labels [batch_size] (0 or 1)
 * @param alpha     Weighting factor for positive class
 * @param gamma     Focusing parameter
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_binary_focal_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double alpha,
    double gamma,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  Contrastive Learning Losses                                        */
/* ================================================================== */

/**
 * Contrastive Loss for metric learning
 * L = (1 - y) * 0.5 * d^2 + y * 0.5 * max(0, margin - d)^2
 * where d = ||x1 - x2||_2
 *
 * @param x1        First embedding [batch_size, embedding_dim]
 * @param x2        Second embedding [batch_size, embedding_dim]
 * @param target    Labels [batch_size] (1 for similar, 0 for dissimilar)
 * @param margin    Margin for dissimilar pairs
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_contrastive_loss(
    hala_tensor_t* x1,
    hala_tensor_t* x2,
    hala_tensor_t* target,
    double margin,
    hala_reduction_t reduction
);

/**
 * Triplet Loss for metric learning
 * L = max(0, ||anchor - positive||_2 - ||anchor - negative||_2 + margin)
 *
 * @param anchor    Anchor embeddings [batch_size, embedding_dim]
 * @param positive  Positive embeddings [batch_size, embedding_dim]
 * @param negative  Negative embeddings [batch_size, embedding_dim]
 * @param margin    Margin parameter
 * @param p         Norm degree (1 or 2)
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_triplet_loss(
    hala_tensor_t* anchor,
    hala_tensor_t* positive,
    hala_tensor_t* negative,
    double margin,
    double p,
    hala_reduction_t reduction
);

/**
 * Triplet Loss with hard negative mining
 *
 * @param embeddings All embeddings [batch_size, embedding_dim]
 * @param labels     Class labels [batch_size]
 * @param margin     Margin parameter
 * @param reduction  Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_triplet_loss_hard_mining(
    hala_tensor_t* embeddings,
    hala_tensor_t* labels,
    double margin,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  KL Divergence                                                      */
/* ================================================================== */

/**
 * Kullback-Leibler Divergence Loss
 * KL(P||Q) = sum(P * log(P/Q))
 *
 * @param input     Log probabilities Q [batch_size, num_classes]
 * @param target    Probabilities P [batch_size, num_classes]
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_kl_div_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  Hinge Loss                                                         */
/* ================================================================== */

/**
 * Hinge Loss for SVM-style classification
 * L = max(0, 1 - y * f(x))
 *
 * @param input     Predictions [batch_size]
 * @param target    Labels [batch_size] (-1 or +1)
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_hinge_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
);

/**
 * Multi-class Hinge Loss
 *
 * @param input     Logits [batch_size, num_classes]
 * @param target    Class indices [batch_size]
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_multiclass_hinge_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  Cosine Embedding Loss                                              */
/* ================================================================== */

/**
 * Cosine Embedding Loss
 * L = 1 - cos(x1, x2)              if y = 1
 *     max(0, cos(x1, x2) - margin) if y = -1
 *
 * @param x1        First embedding [batch_size, embedding_dim]
 * @param x2        Second embedding [batch_size, embedding_dim]
 * @param target    Labels [batch_size] (1 for similar, -1 for dissimilar)
 * @param margin    Margin for dissimilar pairs
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_cosine_embedding_loss(
    hala_tensor_t* x1,
    hala_tensor_t* x2,
    hala_tensor_t* target,
    double margin,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  CTC Loss                                                           */
/* ================================================================== */

/**
 * Connectionist Temporal Classification Loss
 * For sequence-to-sequence tasks (e.g., speech recognition)
 *
 * @param log_probs     Log probabilities [T, batch_size, num_classes]
 * @param targets       Target sequences [batch_size, S]
 * @param input_lengths Length of each input sequence [batch_size]
 * @param target_lengths Length of each target sequence [batch_size]
 * @param blank         Blank label index
 * @param reduction     Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_ctc_loss(
    hala_tensor_t* log_probs,
    hala_tensor_t* targets,
    hala_tensor_t* input_lengths,
    hala_tensor_t* target_lengths,
    int32_t blank,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  Dice Loss (for segmentation)                                       */
/* ================================================================== */

/**
 * Dice Loss for image segmentation
 * Dice = 2 * |X ∩ Y| / (|X| + |Y|)
 * Loss = 1 - Dice
 *
 * @param input     Predictions [batch_size, num_classes, H, W]
 * @param target    Ground truth [batch_size, num_classes, H, W]
 * @param smooth    Smoothing factor to avoid division by zero
 * @param reduction Reduction mode
 * @return Loss tensor
 */
HALA_EXPORT hala_tensor_t* hala_dice_loss(
    hala_tensor_t* input,
    hala_tensor_t* target,
    double smooth,
    hala_reduction_t reduction
);

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

/**
 * Compute pairwise distances between embeddings
 *
 * @param x1    First set of embeddings [N, D]
 * @param x2    Second set of embeddings [M, D]
 * @param p     Norm degree (1 or 2)
 * @return Distance matrix [N, M]
 */
HALA_EXPORT hala_tensor_t* hala_pairwise_distance(
    hala_tensor_t* x1,
    hala_tensor_t* x2,
    double p
);

/**
 * Compute cosine similarity between embeddings
 *
 * @param x1    First set of embeddings [N, D]
 * @param x2    Second set of embeddings [M, D]
 * @return Similarity matrix [N, M]
 */
HALA_EXPORT hala_tensor_t* hala_cosine_similarity(
    hala_tensor_t* x1,
    hala_tensor_t* x2
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_LOSS_FUNCTIONS_H */
