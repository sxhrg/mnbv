/**
 * hala_recsys.h - Recommendation System for HaLa
 *
 * Comprehensive recommendation algorithms including:
 * - Collaborative Filtering (User/Item-based, Matrix Factorization)
 * - Deep Learning Recommendations (NCF, Wide&Deep, DeepFM, DIN, DIEN)
 * - Sequential Recommendations (GRU4Rec, SASRec, BERT4Rec)
 * - Graph-based Recommendations (GNN, Knowledge Graph)
 * - Multi-task Learning (MMoE, PLE)
 *
 * Pure C11 implementation with optimizations for large-scale data.
 */
#pragma once
#ifndef HALA_RECSYS_H
#define HALA_RECSYS_H

#include "../include/hala_array.h"
#include "../include/hala_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  1. COLLABORATIVE FILTERING                                         */
/* ================================================================== */

/* ── User-Based Collaborative Filtering ─────────────────────────── */

typedef struct {
    hala_array_t* user_similarity;  /* [n_users, n_users] */
    hala_array_t* ratings;          /* [n_users, n_items] */
    int32_t n_users;
    int32_t n_items;
    int32_t k_neighbors;
} hala_user_cf_t;

HALA_EXPORT hala_user_cf_t* hala_user_cf_fit(
    const hala_array_t* ratings,    /* [n_users, n_items] sparse */
    int32_t k_neighbors,
    const char* similarity_metric   /* "cosine", "pearson", "jaccard" */
);

HALA_EXPORT hala_array_t* hala_user_cf_predict(
    const hala_user_cf_t* model,
    int32_t user_id,
    int32_t top_k
);

HALA_EXPORT void hala_user_cf_destroy(hala_user_cf_t* model);

/* ── Item-Based Collaborative Filtering ─────────────────────────── */

typedef struct {
    hala_array_t* item_similarity;  /* [n_items, n_items] */
    hala_array_t* ratings;          /* [n_users, n_items] */
    int32_t n_users;
    int32_t n_items;
    int32_t k_neighbors;
} hala_item_cf_t;

HALA_EXPORT hala_item_cf_t* hala_item_cf_fit(
    const hala_array_t* ratings,
    int32_t k_neighbors,
    const char* similarity_metric
);

HALA_EXPORT hala_array_t* hala_item_cf_predict(
    const hala_item_cf_t* model,
    int32_t user_id,
    int32_t top_k
);

HALA_EXPORT void hala_item_cf_destroy(hala_item_cf_t* model);

/* ── Matrix Factorization (SVD) ────────────────────────────────── */

typedef struct {
    hala_array_t* user_factors;     /* [n_users, n_factors] */
    hala_array_t* item_factors;     /* [n_items, n_factors] */
    hala_array_t* user_bias;        /* [n_users] */
    hala_array_t* item_bias;        /* [n_items] */
    double global_mean;
    int32_t n_factors;
} hala_svd_t;

HALA_EXPORT hala_svd_t* hala_svd_fit(
    const hala_array_t* ratings,    /* [n_users, n_items] */
    int32_t n_factors,
    double lr,
    double reg,
    int32_t max_iter
);

HALA_EXPORT double hala_svd_predict_rating(
    const hala_svd_t* model,
    int32_t user_id,
    int32_t item_id
);

HALA_EXPORT hala_array_t* hala_svd_recommend(
    const hala_svd_t* model,
    int32_t user_id,
    int32_t top_k
);

HALA_EXPORT void hala_svd_destroy(hala_svd_t* model);

/* ── Non-negative Matrix Factorization (NMF) ───────────────────── */

typedef struct {
    hala_array_t* W;  /* [n_users, n_factors] */
    hala_array_t* H;  /* [n_factors, n_items] */
    int32_t n_factors;
} hala_nmf_t;

HALA_EXPORT hala_nmf_t* hala_nmf_fit(
    const hala_array_t* ratings,
    int32_t n_factors,
    int32_t max_iter,
    double tol
);

HALA_EXPORT hala_array_t* hala_nmf_recommend(
    const hala_nmf_t* model,
    int32_t user_id,
    int32_t top_k
);

HALA_EXPORT void hala_nmf_destroy(hala_nmf_t* model);

/* ── Alternating Least Squares (ALS) ───────────────────────────── */

typedef struct {
    hala_array_t* user_factors;     /* [n_users, n_factors] */
    hala_array_t* item_factors;     /* [n_items, n_factors] */
    int32_t n_factors;
    double reg_lambda;
    bool implicit;                   /* implicit feedback mode */
} hala_als_t;

HALA_EXPORT hala_als_t* hala_als_fit(
    const hala_array_t* ratings,
    int32_t n_factors,
    double reg_lambda,
    int32_t max_iter,
    bool implicit
);

HALA_EXPORT hala_array_t* hala_als_recommend(
    const hala_als_t* model,
    int32_t user_id,
    int32_t top_k
);

HALA_EXPORT void hala_als_destroy(hala_als_t* model);

/* ── Implicit Feedback Processing ──────────────────────────────── */

typedef struct {
    hala_array_t* confidence;       /* [n_users, n_items] */
    hala_array_t* preference;       /* [n_users, n_items] binary */
    double alpha;                    /* confidence scaling */
} hala_implicit_feedback_t;

HALA_EXPORT hala_implicit_feedback_t* hala_implicit_feedback_create(
    const hala_array_t* interactions,  /* [n_interactions, 3] (user, item, count) */
    int32_t n_users,
    int32_t n_items,
    double alpha
);

HALA_EXPORT void hala_implicit_feedback_destroy(hala_implicit_feedback_t* feedback);

/* ================================================================== */
/*  2. DEEP LEARNING RECOMMENDATIONS                                   */
/* ================================================================== */

/* ── Neural Collaborative Filtering (NCF) ───────────────────────── */

typedef struct {
    hala_array_t* user_embedding;   /* [n_users, embed_dim] */
    hala_array_t* item_embedding;   /* [n_items, embed_dim] */
    hala_array_t* mlp_weights[4];   /* MLP layers */
    hala_array_t* mlp_bias[4];
    int32_t embed_dim;
    int32_t n_layers;
} hala_ncf_t;

HALA_EXPORT hala_ncf_t* hala_ncf_create(
    int32_t n_users,
    int32_t n_items,
    int32_t embed_dim,
    const int32_t* mlp_layers,
    int32_t n_layers
);

HALA_EXPORT void hala_ncf_train(
    hala_ncf_t* model,
    const hala_array_t* train_data,  /* [n_samples, 3] (user, item, rating) */
    double lr,
    int32_t epochs,
    int32_t batch_size
);

HALA_EXPORT double hala_ncf_predict(
    const hala_ncf_t* model,
    int32_t user_id,
    int32_t item_id
);

HALA_EXPORT void hala_ncf_destroy(hala_ncf_t* model);

/* ── Wide & Deep ───────────────────────────────────────────────── */

typedef struct {
    hala_array_t* wide_weights;     /* [n_wide_features] */
    hala_array_t* deep_embeddings;  /* [n_categorical, embed_dim] */
    hala_array_t* deep_weights[3];  /* Deep layers */
    hala_array_t* deep_bias[3];
    hala_array_t* output_weights;   /* [deep_dim + wide_dim] */
    int32_t n_wide_features;
    int32_t n_deep_features;
} hala_wide_deep_t;

HALA_EXPORT hala_wide_deep_t* hala_wide_deep_create(
    int32_t n_wide_features,
    int32_t n_deep_features,
    int32_t embed_dim,
    const int32_t* deep_layers,
    int32_t n_layers
);

HALA_EXPORT void hala_wide_deep_train(
    hala_wide_deep_t* model,
    const hala_array_t* wide_features,
    const hala_array_t* deep_features,
    const hala_array_t* labels,
    double lr,
    int32_t epochs
);

HALA_EXPORT double hala_wide_deep_predict(
    const hala_wide_deep_t* model,
    const hala_array_t* wide_feat,
    const hala_array_t* deep_feat
);

HALA_EXPORT void hala_wide_deep_destroy(hala_wide_deep_t* model);

/* ── DeepFM ────────────────────────────────────────────────────── */

typedef struct {
    hala_array_t* feature_embeddings;  /* [n_features, embed_dim] */
    hala_array_t* fm_weights;          /* [n_features] first-order */
    hala_array_t* dnn_weights[3];      /* Deep layers */
    hala_array_t* dnn_bias[3];
    int32_t n_features;
    int32_t embed_dim;
} hala_deepfm_t;

HALA_EXPORT hala_deepfm_t* hala_deepfm_create(
    int32_t n_features,
    int32_t embed_dim,
    const int32_t* dnn_layers,
    int32_t n_layers
);

HALA_EXPORT void hala_deepfm_train(
    hala_deepfm_t* model,
    const hala_array_t* features,
    const hala_array_t* labels,
    double lr,
    int32_t epochs,
    int32_t batch_size
);

HALA_EXPORT double hala_deepfm_predict(
    const hala_deepfm_t* model,
    const hala_array_t* features
);

HALA_EXPORT void hala_deepfm_destroy(hala_deepfm_t* model);

/* ── Deep Interest Network (DIN) ───────────────────────────────── */

typedef struct {
    hala_array_t* item_embedding;      /* [n_items, embed_dim] */
    hala_array_t* attention_weights;   /* Attention network */
    hala_array_t* dnn_weights[3];
    hala_array_t* dnn_bias[3];
    int32_t embed_dim;
    int32_t max_seq_len;
} hala_din_t;

HALA_EXPORT hala_din_t* hala_din_create(
    int32_t n_items,
    int32_t embed_dim,
    int32_t max_seq_len,
    const int32_t* dnn_layers,
    int32_t n_layers
);

HALA_EXPORT void hala_din_train(
    hala_din_t* model,
    const hala_array_t* user_history,   /* [n_samples, max_seq_len] */
    const hala_array_t* target_items,   /* [n_samples] */
    const hala_array_t* labels,
    double lr,
    int32_t epochs
);

HALA_EXPORT double hala_din_predict(
    const hala_din_t* model,
    const hala_array_t* user_history,
    int32_t target_item
);

HALA_EXPORT void hala_din_destroy(hala_din_t* model);

/* ── Deep Interest Evolution Network (DIEN) ────────────────────── */

typedef struct {
    hala_array_t* item_embedding;      /* [n_items, embed_dim] */
    hala_array_t* gru_weights;         /* GRU for interest evolution */
    hala_array_t* attention_weights;   /* Attention with GRU */
    hala_array_t* dnn_weights[3];
    hala_array_t* dnn_bias[3];
    int32_t embed_dim;
    int32_t gru_hidden_dim;
} hala_dien_t;

HALA_EXPORT hala_dien_t* hala_dien_create(
    int32_t n_items,
    int32_t embed_dim,
    int32_t gru_hidden_dim,
    const int32_t* dnn_layers,
    int32_t n_layers
);

HALA_EXPORT void hala_dien_train(
    hala_dien_t* model,
    const hala_array_t* user_sequences,
    const hala_array_t* target_items,
    const hala_array_t* labels,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_dien_destroy(hala_dien_t* model);

/* ── Autoencoder Recommendation ────────────────────────────────── */

typedef struct {
    hala_array_t* encoder_weights[2];
    hala_array_t* encoder_bias[2];
    hala_array_t* decoder_weights[2];
    hala_array_t* decoder_bias[2];
    int32_t n_items;
    int32_t hidden_dim;
} hala_autoencoder_rec_t;

HALA_EXPORT hala_autoencoder_rec_t* hala_autoencoder_rec_create(
    int32_t n_items,
    int32_t hidden_dim
);

HALA_EXPORT void hala_autoencoder_rec_train(
    hala_autoencoder_rec_t* model,
    const hala_array_t* user_item_matrix,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_autoencoder_rec_destroy(hala_autoencoder_rec_t* model);

/* ================================================================== */
/*  3. SEQUENTIAL RECOMMENDATIONS                                      */
/* ================================================================== */

/* ── RNN Recommendation ─────────────────────────────────────────── */

typedef struct {
    hala_array_t* item_embedding;   /* [n_items, embed_dim] */
    hala_array_t* rnn_weights;      /* RNN parameters */
    hala_array_t* output_weights;   /* [hidden_dim, n_items] */
    int32_t embed_dim;
    int32_t hidden_dim;
    int32_t n_items;
} hala_rnn_rec_t;

HALA_EXPORT hala_rnn_rec_t* hala_rnn_rec_create(
    int32_t n_items,
    int32_t embed_dim,
    int32_t hidden_dim
);

HALA_EXPORT void hala_rnn_rec_train(
    hala_rnn_rec_t* model,
    const hala_array_t* sequences,
    double lr,
    int32_t epochs
);

HALA_EXPORT hala_array_t* hala_rnn_rec_predict_next(
    const hala_rnn_rec_t* model,
    const hala_array_t* sequence,
    int32_t top_k
);

HALA_EXPORT void hala_rnn_rec_destroy(hala_rnn_rec_t* model);

/* ── GRU4Rec ───────────────────────────────────────────────────── */

typedef struct {
    hala_array_t* item_embedding;   /* [n_items, embed_dim] */
    hala_array_t* gru_Wz;           /* Update gate */
    hala_array_t* gru_Wr;           /* Reset gate */
    hala_array_t* gru_Wh;           /* Hidden state */
    hala_array_t* output_weights;
    int32_t embed_dim;
    int32_t hidden_dim;
} hala_gru4rec_t;

HALA_EXPORT hala_gru4rec_t* hala_gru4rec_create(
    int32_t n_items,
    int32_t embed_dim,
    int32_t hidden_dim
);

HALA_EXPORT void hala_gru4rec_train(
    hala_gru4rec_t* model,
    const hala_array_t* sessions,
    double lr,
    int32_t epochs,
    int32_t batch_size
);

HALA_EXPORT hala_array_t* hala_gru4rec_predict(
    const hala_gru4rec_t* model,
    const hala_array_t* session,
    int32_t top_k
);

HALA_EXPORT void hala_gru4rec_destroy(hala_gru4rec_t* model);

/* ── SASRec (Self-Attentive Sequential Recommendation) ──────────── */

typedef struct {
    hala_array_t* item_embedding;      /* [n_items, embed_dim] */
    hala_array_t* position_embedding;  /* [max_len, embed_dim] */
    hala_array_t* attention_weights[4]; /* Multi-head attention layers */
    hala_array_t* ffn_weights[4];      /* Feed-forward network */
    int32_t embed_dim;
    int32_t n_heads;
    int32_t n_blocks;
    int32_t max_len;
} hala_sasrec_t;

HALA_EXPORT hala_sasrec_t* hala_sasrec_create(
    int32_t n_items,
    int32_t embed_dim,
    int32_t n_heads,
    int32_t n_blocks,
    int32_t max_len
);

HALA_EXPORT void hala_sasrec_train(
    hala_sasrec_t* model,
    const hala_array_t* sequences,
    double lr,
    int32_t epochs,
    int32_t batch_size
);

HALA_EXPORT hala_array_t* hala_sasrec_predict(
    const hala_sasrec_t* model,
    const hala_array_t* sequence,
    int32_t top_k
);

HALA_EXPORT void hala_sasrec_destroy(hala_sasrec_t* model);

/* ── BERT4Rec ──────────────────────────────────────────────────── */

typedef struct {
    hala_array_t* item_embedding;      /* [n_items, embed_dim] */
    hala_array_t* position_embedding;  /* [max_len, embed_dim] */
    hala_array_t* transformer_weights[6]; /* Transformer blocks */
    int32_t embed_dim;
    int32_t n_heads;
    int32_t n_layers;
    int32_t max_len;
    double mask_prob;
} hala_bert4rec_t;

HALA_EXPORT hala_bert4rec_t* hala_bert4rec_create(
    int32_t n_items,
    int32_t embed_dim,
    int32_t n_heads,
    int32_t n_layers,
    int32_t max_len,
    double mask_prob
);

HALA_EXPORT void hala_bert4rec_train(
    hala_bert4rec_t* model,
    const hala_array_t* sequences,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_bert4rec_destroy(hala_bert4rec_t* model);

/* ── Session-based Recommendation ───────────────────────────────── */

typedef struct {
    hala_array_t* item_embedding;
    hala_array_t* session_graph;       /* Graph structure */
    hala_array_t* gnn_weights[2];      /* Graph neural network */
    int32_t embed_dim;
} hala_session_rec_t;

HALA_EXPORT hala_session_rec_t* hala_session_rec_create(
    int32_t n_items,
    int32_t embed_dim
);

HALA_EXPORT void hala_session_rec_train(
    hala_session_rec_t* model,
    const hala_array_t* sessions,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_session_rec_destroy(hala_session_rec_t* model);

/* ================================================================== */
/*  4. GRAPH-BASED RECOMMENDATIONS                                     */
/* ================================================================== */

/* ── Graph Neural Network Recommendation ────────────────────────── */

typedef struct {
    hala_array_t* node_embedding;      /* [n_nodes, embed_dim] */
    hala_array_t* edge_index;          /* [2, n_edges] */
    hala_array_t* gnn_weights[3];      /* GNN layers */
    int32_t n_users;
    int32_t n_items;
    int32_t embed_dim;
    int32_t n_layers;
} hala_gnn_rec_t;

HALA_EXPORT hala_gnn_rec_t* hala_gnn_rec_create(
    int32_t n_users,
    int32_t n_items,
    int32_t embed_dim,
    int32_t n_layers
);

HALA_EXPORT void hala_gnn_rec_build_graph(
    hala_gnn_rec_t* model,
    const hala_array_t* interactions  /* [n_edges, 2] */
);

HALA_EXPORT void hala_gnn_rec_train(
    hala_gnn_rec_t* model,
    const hala_array_t* train_edges,
    double lr,
    int32_t epochs
);

HALA_EXPORT hala_array_t* hala_gnn_rec_recommend(
    const hala_gnn_rec_t* model,
    int32_t user_id,
    int32_t top_k
);

HALA_EXPORT void hala_gnn_rec_destroy(hala_gnn_rec_t* model);

/* ── Knowledge Graph Recommendation ─────────────────────────────── */

typedef struct {
    hala_array_t* entity_embedding;    /* [n_entities, embed_dim] */
    hala_array_t* relation_embedding;  /* [n_relations, embed_dim] */
    hala_array_t* kg_edges;            /* [n_edges, 3] (head, rel, tail) */
    hala_array_t* attention_weights;
    int32_t n_entities;
    int32_t n_relations;
} hala_kg_rec_t;

HALA_EXPORT hala_kg_rec_t* hala_kg_rec_create(
    int32_t n_entities,
    int32_t n_relations,
    int32_t embed_dim
);

HALA_EXPORT void hala_kg_rec_load_kg(
    hala_kg_rec_t* model,
    const hala_array_t* kg_triples  /* [n_triples, 3] */
);

HALA_EXPORT void hala_kg_rec_train(
    hala_kg_rec_t* model,
    const hala_array_t* user_item_pairs,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_kg_rec_destroy(hala_kg_rec_t* model);

/* ── Social Network Recommendation ──────────────────────────────── */

typedef struct {
    hala_array_t* user_embedding;      /* [n_users, embed_dim] */
    hala_array_t* item_embedding;      /* [n_items, embed_dim] */
    hala_array_t* social_graph;        /* [n_users, n_users] */
    hala_array_t* social_weights[2];   /* Social influence layers */
    int32_t embed_dim;
} hala_social_rec_t;

HALA_EXPORT hala_social_rec_t* hala_social_rec_create(
    int32_t n_users,
    int32_t n_items,
    int32_t embed_dim
);

HALA_EXPORT void hala_social_rec_set_social_graph(
    hala_social_rec_t* model,
    const hala_array_t* social_edges  /* [n_edges, 2] */
);

HALA_EXPORT void hala_social_rec_train(
    hala_social_rec_t* model,
    const hala_array_t* ratings,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_social_rec_destroy(hala_social_rec_t* model);

/* ── Heterogeneous Graph Recommendation ─────────────────────────── */

typedef struct {
    hala_array_t* node_embeddings[4];  /* Different node types */
    hala_array_t* edge_types;          /* [n_edges] */
    hala_array_t* metapath_weights[3]; /* Metapath-based aggregation */
    int32_t n_node_types;
    int32_t n_edge_types;
    int32_t embed_dim;
} hala_hetero_graph_rec_t;

HALA_EXPORT hala_hetero_graph_rec_t* hala_hetero_graph_rec_create(
    const int32_t* n_nodes_per_type,
    int32_t n_node_types,
    int32_t n_edge_types,
    int32_t embed_dim
);

HALA_EXPORT void hala_hetero_graph_rec_train(
    hala_hetero_graph_rec_t* model,
    const hala_array_t* edges,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_hetero_graph_rec_destroy(hala_hetero_graph_rec_t* model);

/* ================================================================== */
/*  5. MULTI-TASK LEARNING                                             */
/* ================================================================== */

/* ── Multi-Objective Optimization ───────────────────────────────── */

typedef struct {
    hala_array_t* shared_embedding;    /* [n_features, embed_dim] */
    hala_array_t* task_weights[3];     /* Per-task towers */
    hala_array_t* task_bias[3];
    int32_t n_tasks;
    double task_weights_balance[3];    /* Task weight balancing */
} hala_multi_objective_t;

HALA_EXPORT hala_multi_objective_t* hala_multi_objective_create(
    int32_t n_features,
    int32_t embed_dim,
    int32_t n_tasks,
    const int32_t* tower_dims,
    int32_t n_layers
);

HALA_EXPORT void hala_multi_objective_train(
    hala_multi_objective_t* model,
    const hala_array_t* features,
    const hala_array_t* labels,        /* [n_samples, n_tasks] */
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_multi_objective_destroy(hala_multi_objective_t* model);

/* ── MMoE (Multi-gate Mixture-of-Experts) ───────────────────────── */

typedef struct {
    hala_array_t* expert_weights[8];   /* Multiple experts */
    hala_array_t* expert_bias[8];
    hala_array_t* gate_weights[3];     /* Per-task gates */
    hala_array_t* tower_weights[3];    /* Task-specific towers */
    int32_t n_experts;
    int32_t n_tasks;
    int32_t expert_dim;
} hala_mmoe_t;

HALA_EXPORT hala_mmoe_t* hala_mmoe_create(
    int32_t input_dim,
    int32_t n_experts,
    int32_t expert_dim,
    int32_t n_tasks
);

HALA_EXPORT void hala_mmoe_train(
    hala_mmoe_t* model,
    const hala_array_t* features,
    const hala_array_t* labels,
    double lr,
    int32_t epochs,
    int32_t batch_size
);

HALA_EXPORT hala_array_t* hala_mmoe_predict(
    const hala_mmoe_t* model,
    const hala_array_t* features
);

HALA_EXPORT void hala_mmoe_destroy(hala_mmoe_t* model);

/* ── PLE (Progressive Layered Extraction) ───────────────────────── */

typedef struct {
    hala_array_t* shared_experts[4];   /* Shared experts across tasks */
    hala_array_t* task_experts[6];     /* Task-specific experts */
    hala_array_t* gate_weights[6];     /* Gates for each layer */
    int32_t n_levels;
    int32_t n_shared_experts;
    int32_t n_task_experts;
    int32_t n_tasks;
} hala_ple_t;

HALA_EXPORT hala_ple_t* hala_ple_create(
    int32_t input_dim,
    int32_t n_levels,
    int32_t n_shared_experts,
    int32_t n_task_experts,
    int32_t n_tasks
);

HALA_EXPORT void hala_ple_train(
    hala_ple_t* model,
    const hala_array_t* features,
    const hala_array_t* labels,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_ple_destroy(hala_ple_t* model);

/* ── Transfer Learning for Recommendations ──────────────────────── */

typedef struct {
    hala_array_t* source_embeddings;   /* Pre-trained embeddings */
    hala_array_t* target_embeddings;   /* Target domain embeddings */
    hala_array_t* transfer_weights[2]; /* Domain adaptation layers */
    int32_t source_dim;
    int32_t target_dim;
} hala_transfer_rec_t;

HALA_EXPORT hala_transfer_rec_t* hala_transfer_rec_create(
    int32_t source_dim,
    int32_t target_dim,
    const hala_array_t* pretrained_embeddings
);

HALA_EXPORT void hala_transfer_rec_train(
    hala_transfer_rec_t* model,
    const hala_array_t* target_data,
    double lr,
    int32_t epochs
);

HALA_EXPORT void hala_transfer_rec_destroy(hala_transfer_rec_t* model);

/* ================================================================== */
/*  6. EVALUATION AND OPTIMIZATION                                     */
/* ================================================================== */

/* ── Offline Evaluation Metrics ─────────────────────────────────── */

typedef struct {
    double rmse;
    double mae;
    double auc;
    double ndcg;
    double precision_at_k;
    double recall_at_k;
    double f1_at_k;
    double map;  /* Mean Average Precision */
    double mrr;  /* Mean Reciprocal Rank */
} hala_recsys_metrics_t;

HALA_EXPORT hala_recsys_metrics_t hala_recsys_evaluate(
    const hala_array_t* predictions,
    const hala_array_t* ground_truth,
    int32_t k
);

HALA_EXPORT double hala_recsys_rmse(
    const hala_array_t* predictions,
    const hala_array_t* ground_truth
);

HALA_EXPORT double hala_recsys_mae(
    const hala_array_t* predictions,
    const hala_array_t* ground_truth
);

HALA_EXPORT double hala_recsys_auc(
    const hala_array_t* scores,
    const hala_array_t* labels
);

HALA_EXPORT double hala_recsys_ndcg_at_k(
    const hala_array_t* ranked_list,
    const hala_array_t* relevance,
    int32_t k
);

HALA_EXPORT double hala_recsys_precision_at_k(
    const hala_array_t* recommendations,
    const hala_array_t* ground_truth,
    int32_t k
);

HALA_EXPORT double hala_recsys_recall_at_k(
    const hala_array_t* recommendations,
    const hala_array_t* ground_truth,
    int32_t k
);

HALA_EXPORT double hala_recsys_map(
    const hala_array_t* ranked_lists,
    const hala_array_t* ground_truth
);

HALA_EXPORT double hala_recsys_mrr(
    const hala_array_t* ranked_lists,
    const hala_array_t* ground_truth
);

/* ── A/B Testing Framework ──────────────────────────────────────── */

typedef struct {
    hala_array_t* group_a_metrics;
    hala_array_t* group_b_metrics;
    double p_value;
    double confidence_interval[2];
    bool is_significant;
} hala_ab_test_result_t;

HALA_EXPORT hala_ab_test_result_t hala_recsys_ab_test(
    const hala_array_t* group_a_data,
    const hala_array_t* group_b_data,
    const char* metric_name,
    double alpha
);

HALA_EXPORT void hala_ab_test_result_destroy(hala_ab_test_result_t* result);

/* ── Cold Start Handling ────────────────────────────────────────── */

typedef struct {
    hala_array_t* content_features;    /* Item content features */
    hala_array_t* popularity_scores;   /* Item popularity */
    hala_array_t* demographic_features; /* User demographics */
    hala_array_t* hybrid_weights;      /* Hybrid strategy weights */
} hala_cold_start_t;

HALA_EXPORT hala_cold_start_t* hala_cold_start_create(
    int32_t n_items,
    int32_t n_users,
    int32_t content_dim
);

HALA_EXPORT hala_array_t* hala_cold_start_recommend_new_user(
    const hala_cold_start_t* handler,
    const hala_array_t* user_features,
    int32_t top_k
);

HALA_EXPORT hala_array_t* hala_cold_start_recommend_new_item(
    const hala_cold_start_t* handler,
    const hala_array_t* item_features,
    int32_t user_id
);

HALA_EXPORT void hala_cold_start_destroy(hala_cold_start_t* handler);

/* ── Diversity and Novelty ──────────────────────────────────────── */

typedef struct {
    double diversity_score;
    double novelty_score;
    double coverage;
    double serendipity;
} hala_diversity_metrics_t;

HALA_EXPORT hala_diversity_metrics_t hala_recsys_diversity(
    const hala_array_t* recommendations,
    const hala_array_t* item_features,
    const hala_array_t* popularity
);

HALA_EXPORT hala_array_t* hala_recsys_diversify(
    const hala_array_t* candidates,
    const hala_array_t* item_features,
    int32_t top_k,
    double diversity_weight
);

/* ── Real-time Recommendation ───────────────────────────────────── */

typedef struct {
    void* model_cache;                 /* Cached model parameters */
    hala_array_t* user_state;          /* Real-time user state */
    hala_array_t* item_index;          /* Fast item lookup */
    int32_t cache_size;
    double update_threshold;
} hala_realtime_rec_t;

HALA_EXPORT hala_realtime_rec_t* hala_realtime_rec_create(
    int32_t n_users,
    int32_t n_items,
    int32_t cache_size
);

HALA_EXPORT void hala_realtime_rec_update_user_state(
    hala_realtime_rec_t* rec,
    int32_t user_id,
    const hala_array_t* new_interactions
);

HALA_EXPORT hala_array_t* hala_realtime_rec_predict(
    const hala_realtime_rec_t* rec,
    int32_t user_id,
    int32_t top_k,
    double latency_budget_ms
);

HALA_EXPORT void hala_realtime_rec_destroy(hala_realtime_rec_t* rec);

/* ── Batch Inference Optimization ───────────────────────────────── */

typedef struct {
    int32_t batch_size;
    int32_t n_threads;
    bool use_simd;
    bool use_gpu;
} hala_batch_config_t;

HALA_EXPORT hala_array_t* hala_recsys_batch_predict(
    const void* model,
    const char* model_type,
    const hala_array_t* batch_data,
    const hala_batch_config_t* config
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RECSYS_H */

