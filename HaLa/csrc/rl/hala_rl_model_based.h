/**
 * hala_rl_model_based.h - Model-Based Reinforcement Learning
 *
 * Implements model-based RL algorithms:
 *   - Dyna-Q (model-based planning with Q-learning)
 *   - Dyna-Q+ (with exploration bonus)
 *   - World Models (learn environment dynamics)
 *   - Model Predictive Control (MPC)
 *   - Imagination-Augmented Agents
 *   - MBPO (Model-Based Policy Optimization)
 *   - PETS (Probabilistic Ensembles with Trajectory Sampling)
 *   - Dreamer (world model with latent imagination)
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_MODEL_BASED_H
#define HALA_RL_MODEL_BASED_H

#include "hala_rl_core.h"
#include "../ml/hala_nn_layers.h"
#include "../ml/hala_optimizers.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Transition Model (Dynamics Model)                                  */
/* ================================================================== */

typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;         /* Outputs next_state and reward */
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
} hala_transition_model_t;

HALA_EXPORT hala_transition_model_t* hala_transition_model_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim
);

HALA_EXPORT void hala_transition_model_forward(
    hala_transition_model_t* model,
    hala_tensor_t* state,
    hala_tensor_t* action,
    hala_tensor_t** next_state,
    hala_tensor_t** reward
);

HALA_EXPORT void hala_transition_model_train(
    hala_transition_model_t* model,
    hala_optimizer_t* optimizer,
    hala_tensor_t* states,
    hala_tensor_t* actions,
    hala_tensor_t* next_states,
    hala_tensor_t* rewards,
    int32_t batch_size
);

HALA_EXPORT void hala_transition_model_destroy(hala_transition_model_t* model);

/* ================================================================== */
/*  Probabilistic Ensemble Model                                       */
/* ================================================================== */

typedef struct {
    hala_transition_model_t** models;   /* Ensemble of models */
    int32_t num_models;
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
} hala_ensemble_model_t;

HALA_EXPORT hala_ensemble_model_t* hala_ensemble_model_create(
    int32_t num_models,
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim
);

HALA_EXPORT void hala_ensemble_model_forward(
    hala_ensemble_model_t* ensemble,
    hala_tensor_t* state,
    hala_tensor_t* action,
    hala_tensor_t** next_states,    /* [num_models, state_dim] */
    hala_tensor_t** rewards,        /* [num_models, 1] */
    hala_tensor_t** uncertainties   /* Epistemic uncertainty */
);

HALA_EXPORT void hala_ensemble_model_train(
    hala_ensemble_model_t* ensemble,
    hala_optimizer_t** optimizers,
    hala_tensor_t* states,
    hala_tensor_t* actions,
    hala_tensor_t* next_states,
    hala_tensor_t* rewards,
    int32_t batch_size
);

HALA_EXPORT void hala_ensemble_model_destroy(hala_ensemble_model_t* ensemble);

/* ================================================================== */
/*  Dyna-Q                                                             */
/* ================================================================== */

typedef struct {
    int32_t state;
    int32_t action;
    int32_t next_state;
    double reward;
} hala_model_transition_t;

typedef struct {
    /* Q-learning component */
    int32_t num_states;
    int32_t num_actions;
    double** q_table;           /* [num_states][num_actions] */
    double alpha;               /* Learning rate */
    double gamma;               /* Discount factor */
    hala_exploration_t* exploration;

    /* Model component */
    hala_model_transition_t** model;    /* [num_states][num_actions] */
    int32_t planning_steps;     /* Number of planning steps per real step */

    /* Experience tracking */
    int32_t** state_action_visits;      /* Track visited state-action pairs */
} hala_dyna_q_t;

HALA_EXPORT hala_dyna_q_t* hala_dyna_q_create(
    int32_t num_states,
    int32_t num_actions,
    double alpha,
    double gamma,
    int32_t planning_steps,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_dyna_q_select_action(
    hala_dyna_q_t* agent,
    int32_t state
);

HALA_EXPORT void hala_dyna_q_update(
    hala_dyna_q_t* agent,
    int32_t state,
    int32_t action,
    double reward,
    int32_t next_state,
    bool done
);

HALA_EXPORT void hala_dyna_q_planning(hala_dyna_q_t* agent);
HALA_EXPORT void hala_dyna_q_destroy(hala_dyna_q_t* agent);

/* ================================================================== */
/*  Dyna-Q+ (with exploration bonus)                                   */
/* ================================================================== */

typedef struct {
    /* Q-learning component */
    int32_t num_states;
    int32_t num_actions;
    double** q_table;           /* [num_states][num_actions] */
    double alpha;
    double gamma;
    hala_exploration_t* exploration;

    /* Model component */
    hala_model_transition_t** model;
    int32_t planning_steps;

    /* Exploration bonus */
    int32_t** time_since_visit;         /* Time since last visit */
    double kappa;                       /* Exploration bonus weight */
    int32_t time_step;
} hala_dyna_q_plus_t;

HALA_EXPORT hala_dyna_q_plus_t* hala_dyna_q_plus_create(
    int32_t num_states,
    int32_t num_actions,
    double alpha,
    double gamma,
    int32_t planning_steps,
    double kappa,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_dyna_q_plus_select_action(
    hala_dyna_q_plus_t* agent,
    int32_t state
);

HALA_EXPORT void hala_dyna_q_plus_update(
    hala_dyna_q_plus_t* agent,
    int32_t state,
    int32_t action,
    double reward,
    int32_t next_state,
    bool done
);

HALA_EXPORT void hala_dyna_q_plus_destroy(hala_dyna_q_plus_t* agent);

/* ================================================================== */
/*  World Model                                                        */
/* ================================================================== */

typedef struct {
    /* VAE encoder for state representation */
    hala_linear_t* encoder_fc1;
    hala_linear_t* encoder_fc2;
    hala_linear_t* encoder_mean;
    hala_linear_t* encoder_logvar;

    /* Recurrent dynamics model (LSTM/GRU) */
    hala_linear_t* rnn_input;
    hala_linear_t* rnn_hidden;
    hala_linear_t* rnn_output;

    /* Decoder */
    hala_linear_t* decoder_fc1;
    hala_linear_t* decoder_fc2;
    hala_linear_t* decoder_output;

    /* Reward predictor */
    hala_linear_t* reward_fc1;
    hala_linear_t* reward_fc2;

    /* Done predictor */
    hala_linear_t* done_fc1;
    hala_linear_t* done_fc2;

    int32_t state_dim;
    int32_t action_dim;
    int32_t latent_dim;
    int32_t hidden_dim;
} hala_world_model_t;

HALA_EXPORT hala_world_model_t* hala_world_model_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t latent_dim,
    int32_t hidden_dim
);

HALA_EXPORT void hala_world_model_encode(
    hala_world_model_t* model,
    hala_tensor_t* state,
    hala_tensor_t** latent_mean,
    hala_tensor_t** latent_logvar
);

HALA_EXPORT void hala_world_model_predict(
    hala_world_model_t* model,
    hala_tensor_t* latent,
    hala_tensor_t* action,
    hala_tensor_t* hidden_state,
    hala_tensor_t** next_latent,
    hala_tensor_t** next_hidden,
    hala_tensor_t** reward,
    hala_tensor_t** done
);

HALA_EXPORT hala_tensor_t* hala_world_model_decode(
    hala_world_model_t* model,
    hala_tensor_t* latent
);

HALA_EXPORT void hala_world_model_train(
    hala_world_model_t* model,
    hala_optimizer_t* optimizer,
    hala_tensor_t* states,
    hala_tensor_t* actions,
    hala_tensor_t* next_states,
    hala_tensor_t* rewards,
    hala_tensor_t* dones,
    int32_t batch_size
);

HALA_EXPORT void hala_world_model_destroy(hala_world_model_t* model);

/* ================================================================== */
/*  Model Predictive Control (MPC)                                     */
/* ================================================================== */

typedef struct {
    hala_transition_model_t* model;
    int32_t state_dim;
    int32_t action_dim;
    int32_t horizon;            /* Planning horizon */
    int32_t num_samples;        /* Number of action sequences to sample */
    int32_t num_elites;         /* Number of best sequences to keep */
    int32_t num_iterations;     /* CEM iterations */
    double gamma;               /* Discount factor */

    /* Action bounds */
    double* action_low;
    double* action_high;
} hala_mpc_t;

HALA_EXPORT hala_mpc_t* hala_mpc_create(
    hala_transition_model_t* model,
    int32_t state_dim,
    int32_t action_dim,
    int32_t horizon,
    int32_t num_samples,
    int32_t num_elites,
    int32_t num_iterations,
    double gamma,
    const double* action_low,
    const double* action_high
);

HALA_EXPORT hala_array_t* hala_mpc_plan(
    hala_mpc_t* controller,
    hala_array_t* current_state
);

HALA_EXPORT void hala_mpc_destroy(hala_mpc_t* controller);

/* ================================================================== */
/*  Imagination-Augmented Agent                                        */
/* ================================================================== */

typedef struct {
    hala_world_model_t* world_model;
    hala_policy_network_t* policy;
    hala_value_network_t* value;
    hala_optimizer_t* policy_optimizer;
    hala_optimizer_t* value_optimizer;
    hala_optimizer_t* model_optimizer;

    int32_t state_dim;
    int32_t action_dim;
    int32_t latent_dim;
    int32_t imagination_horizon;    /* How far to imagine */
    int32_t num_imaginations;       /* Number of imagined trajectories */
    double gamma;
    double model_lr;
    double policy_lr;
    double value_lr;
} hala_i2a_t;

HALA_EXPORT hala_i2a_t* hala_i2a_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t latent_dim,
    int32_t hidden_dim,
    int32_t imagination_horizon,
    int32_t num_imaginations,
    double gamma,
    double model_lr,
    double policy_lr,
    double value_lr
);

HALA_EXPORT int32_t hala_i2a_select_action(
    hala_i2a_t* agent,
    hala_array_t* state
);

HALA_EXPORT void hala_i2a_train_model(
    hala_i2a_t* agent,
    hala_replay_buffer_t* buffer,
    int32_t batch_size
);

HALA_EXPORT void hala_i2a_train_policy(
    hala_i2a_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT void hala_i2a_destroy(hala_i2a_t* agent);

/* ================================================================== */
/*  MBPO (Model-Based Policy Optimization)                             */
/* ================================================================== */

typedef struct {
    hala_ensemble_model_t* ensemble;
    hala_sac_t* policy;                 /* Use SAC as policy */
    hala_replay_buffer_t* env_buffer;   /* Real environment data */
    hala_replay_buffer_t* model_buffer; /* Simulated data */
    hala_optimizer_t** model_optimizers;

    int32_t state_dim;
    int32_t action_dim;
    int32_t num_models;
    int32_t rollout_length;     /* Length of model rollouts */
    int32_t num_rollouts;       /* Number of rollouts per real transition */
    double model_train_freq;    /* How often to train model */
    double real_ratio;          /* Ratio of real to simulated data */
} hala_mbpo_t;

HALA_EXPORT hala_mbpo_t* hala_mbpo_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    int32_t num_models,
    int32_t rollout_length,
    int32_t num_rollouts,
    double model_train_freq,
    double real_ratio,
    int32_t env_buffer_capacity,
    int32_t model_buffer_capacity
);

HALA_EXPORT hala_array_t* hala_mbpo_select_action(
    hala_mbpo_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_mbpo_store_transition(
    hala_mbpo_t* agent,
    hala_array_t* state,
    hala_array_t* action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT void hala_mbpo_train_model(hala_mbpo_t* agent, int32_t batch_size);
HALA_EXPORT void hala_mbpo_generate_rollouts(hala_mbpo_t* agent);
HALA_EXPORT double hala_mbpo_train_policy(hala_mbpo_t* agent);
HALA_EXPORT void hala_mbpo_destroy(hala_mbpo_t* agent);

/* ================================================================== */
/*  PETS (Probabilistic Ensembles with Trajectory Sampling)            */
/* ================================================================== */

typedef struct {
    hala_ensemble_model_t* ensemble;
    hala_optimizer_t** model_optimizers;

    int32_t state_dim;
    int32_t action_dim;
    int32_t num_models;
    int32_t horizon;            /* Planning horizon */
    int32_t num_particles;      /* Number of particles for planning */
    int32_t num_iterations;     /* CEM iterations */
    int32_t num_elites;
    double gamma;

    /* Action bounds */
    double* action_low;
    double* action_high;
} hala_pets_t;

HALA_EXPORT hala_pets_t* hala_pets_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    int32_t num_models,
    int32_t horizon,
    int32_t num_particles,
    int32_t num_iterations,
    int32_t num_elites,
    double gamma,
    const double* action_low,
    const double* action_high
);

HALA_EXPORT void hala_pets_train_model(
    hala_pets_t* agent,
    hala_replay_buffer_t* buffer,
    int32_t batch_size,
    int32_t epochs
);

HALA_EXPORT hala_array_t* hala_pets_plan(
    hala_pets_t* agent,
    hala_array_t* current_state
);

HALA_EXPORT void hala_pets_destroy(hala_pets_t* agent);

/* ================================================================== */
/*  Dreamer (World Model with Latent Imagination)                      */
/* ================================================================== */

typedef struct {
    hala_world_model_t* world_model;
    hala_policy_network_t* actor;
    hala_value_network_t* critic;
    hala_optimizer_t* model_optimizer;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;

    int32_t state_dim;
    int32_t action_dim;
    int32_t latent_dim;
    int32_t hidden_dim;
    int32_t imagination_horizon;
    double gamma;
    double lambda;              /* GAE parameter */
    double model_lr;
    double actor_lr;
    double critic_lr;
} hala_dreamer_t;

HALA_EXPORT hala_dreamer_t* hala_dreamer_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t latent_dim,
    int32_t hidden_dim,
    int32_t imagination_horizon,
    double gamma,
    double lambda,
    double model_lr,
    double actor_lr,
    double critic_lr
);

HALA_EXPORT int32_t hala_dreamer_select_action(
    hala_dreamer_t* agent,
    hala_array_t* state
);

HALA_EXPORT void hala_dreamer_train(
    hala_dreamer_t* agent,
    hala_replay_buffer_t* buffer,
    int32_t batch_size
);

HALA_EXPORT void hala_dreamer_destroy(hala_dreamer_t* agent);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_MODEL_BASED_H */
