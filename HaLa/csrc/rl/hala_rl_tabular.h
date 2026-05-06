/**
 * hala_rl_tabular.h - Tabular Reinforcement Learning Algorithms
 *
 * Implements classic tabular RL methods:
 *   - Q-Learning
 *   - SARSA (State-Action-Reward-State-Action)
 *   - Expected SARSA
 *   - Monte Carlo methods (First-Visit, Every-Visit)
 *   - Temporal Difference Learning (TD(0), TD(λ))
 *   - Policy Iteration
 *   - Value Iteration
 *   - N-Step methods
 *
 * These algorithms work with discrete state and action spaces.
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_TABULAR_H
#define HALA_RL_TABULAR_H

#include "hala_rl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Q-Learning                                                         */
/* ================================================================== */

typedef struct {
    int32_t num_states;
    int32_t num_actions;
    double** q_table;           /* [num_states][num_actions] */
    double alpha;               /* Learning rate */
    double gamma;               /* Discount factor */
    hala_exploration_t* exploration;
} hala_qlearning_t;

HALA_EXPORT hala_qlearning_t* hala_qlearning_create(
    int32_t num_states,
    int32_t num_actions,
    double alpha,
    double gamma,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_qlearning_select_action(
    hala_qlearning_t* agent,
    int32_t state
);

HALA_EXPORT void hala_qlearning_update(
    hala_qlearning_t* agent,
    int32_t state,
    int32_t action,
    double reward,
    int32_t next_state,
    bool done
);

HALA_EXPORT double hala_qlearning_get_value(
    hala_qlearning_t* agent,
    int32_t state
);

HALA_EXPORT void hala_qlearning_save(hala_qlearning_t* agent, const char* filename);
HALA_EXPORT hala_qlearning_t* hala_qlearning_load(const char* filename);
HALA_EXPORT void hala_qlearning_destroy(hala_qlearning_t* agent);

/* ================================================================== */
/*  SARSA                                                              */
/* ================================================================== */

typedef struct {
    int32_t num_states;
    int32_t num_actions;
    double** q_table;           /* [num_states][num_actions] */
    double alpha;               /* Learning rate */
    double gamma;               /* Discount factor */
    hala_exploration_t* exploration;
} hala_sarsa_t;

HALA_EXPORT hala_sarsa_t* hala_sarsa_create(
    int32_t num_states,
    int32_t num_actions,
    double alpha,
    double gamma,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_sarsa_select_action(
    hala_sarsa_t* agent,
    int32_t state
);

HALA_EXPORT void hala_sarsa_update(
    hala_sarsa_t* agent,
    int32_t state,
    int32_t action,
    double reward,
    int32_t next_state,
    int32_t next_action,
    bool done
);

HALA_EXPORT void hala_sarsa_destroy(hala_sarsa_t* agent);

/* ================================================================== */
/*  Expected SARSA                                                     */
/* ================================================================== */

typedef struct {
    int32_t num_states;
    int32_t num_actions;
    double** q_table;           /* [num_states][num_actions] */
    double alpha;               /* Learning rate */
    double gamma;               /* Discount factor */
    hala_exploration_t* exploration;
} hala_expected_sarsa_t;

HALA_EXPORT hala_expected_sarsa_t* hala_expected_sarsa_create(
    int32_t num_states,
    int32_t num_actions,
    double alpha,
    double gamma,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_expected_sarsa_select_action(
    hala_expected_sarsa_t* agent,
    int32_t state
);

HALA_EXPORT void hala_expected_sarsa_update(
    hala_expected_sarsa_t* agent,
    int32_t state,
    int32_t action,
    double reward,
    int32_t next_state,
    bool done
);

HALA_EXPORT void hala_expected_sarsa_destroy(hala_expected_sarsa_t* agent);

/* ================================================================== */
/*  Monte Carlo Methods                                                */
/* ================================================================== */

typedef enum {
    HALA_MC_FIRST_VISIT,
    HALA_MC_EVERY_VISIT
} hala_mc_type_t;

typedef struct {
    int32_t state;
    int32_t action;
    double reward;
} hala_mc_step_t;

typedef struct {
    int32_t num_states;
    int32_t num_actions;
    double** q_table;           /* [num_states][num_actions] */
    int32_t** visit_count;      /* [num_states][num_actions] */
    double gamma;               /* Discount factor */
    hala_mc_type_t type;
    hala_exploration_t* exploration;
} hala_monte_carlo_t;

HALA_EXPORT hala_monte_carlo_t* hala_monte_carlo_create(
    int32_t num_states,
    int32_t num_actions,
    double gamma,
    hala_mc_type_t type,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_monte_carlo_select_action(
    hala_monte_carlo_t* agent,
    int32_t state
);

HALA_EXPORT void hala_monte_carlo_update_episode(
    hala_monte_carlo_t* agent,
    hala_mc_step_t* episode,
    int32_t episode_length
);

HALA_EXPORT void hala_monte_carlo_destroy(hala_monte_carlo_t* agent);

/* ================================================================== */
/*  Temporal Difference Learning                                       */
/* ================================================================== */

/* TD(0) - same as SARSA but for value function */
typedef struct {
    int32_t num_states;
    double* v_table;            /* [num_states] */
    double alpha;               /* Learning rate */
    double gamma;               /* Discount factor */
} hala_td0_t;

HALA_EXPORT hala_td0_t* hala_td0_create(
    int32_t num_states,
    double alpha,
    double gamma
);

HALA_EXPORT void hala_td0_update(
    hala_td0_t* agent,
    int32_t state,
    double reward,
    int32_t next_state,
    bool done
);

HALA_EXPORT double hala_td0_get_value(hala_td0_t* agent, int32_t state);
HALA_EXPORT void hala_td0_destroy(hala_td0_t* agent);

/* TD(λ) with eligibility traces */
typedef struct {
    int32_t num_states;
    double* v_table;            /* [num_states] */
    double* eligibility;        /* [num_states] */
    double alpha;               /* Learning rate */
    double gamma;               /* Discount factor */
    double lambda;              /* Trace decay parameter */
} hala_td_lambda_t;

HALA_EXPORT hala_td_lambda_t* hala_td_lambda_create(
    int32_t num_states,
    double alpha,
    double gamma,
    double lambda
);

HALA_EXPORT void hala_td_lambda_update(
    hala_td_lambda_t* agent,
    int32_t state,
    double reward,
    int32_t next_state,
    bool done
);

HALA_EXPORT void hala_td_lambda_reset_traces(hala_td_lambda_t* agent);
HALA_EXPORT void hala_td_lambda_destroy(hala_td_lambda_t* agent);

/* ================================================================== */
/*  Policy Iteration                                                   */
/* ================================================================== */

typedef struct {
    int32_t num_states;
    int32_t num_actions;
    double** transition_probs;  /* [num_states][num_actions][num_states] (flattened) */
    double** rewards;           /* [num_states][num_actions] */
    int32_t* policy;            /* [num_states] */
    double* values;             /* [num_states] */
    double gamma;               /* Discount factor */
    double theta;               /* Convergence threshold */
} hala_policy_iteration_t;

HALA_EXPORT hala_policy_iteration_t* hala_policy_iteration_create(
    int32_t num_states,
    int32_t num_actions,
    double gamma,
    double theta
);

HALA_EXPORT void hala_policy_iteration_set_dynamics(
    hala_policy_iteration_t* agent,
    int32_t state,
    int32_t action,
    int32_t next_state,
    double prob,
    double reward
);

HALA_EXPORT void hala_policy_iteration_solve(hala_policy_iteration_t* agent);
HALA_EXPORT int32_t hala_policy_iteration_get_action(
    hala_policy_iteration_t* agent,
    int32_t state
);

HALA_EXPORT void hala_policy_iteration_destroy(hala_policy_iteration_t* agent);

/* ================================================================== */
/*  Value Iteration                                                    */
/* ================================================================== */

typedef struct {
    int32_t num_states;
    int32_t num_actions;
    double** transition_probs;  /* [num_states][num_actions][num_states] (flattened) */
    double** rewards;           /* [num_states][num_actions] */
    double* values;             /* [num_states] */
    double gamma;               /* Discount factor */
    double theta;               /* Convergence threshold */
} hala_value_iteration_t;

HALA_EXPORT hala_value_iteration_t* hala_value_iteration_create(
    int32_t num_states,
    int32_t num_actions,
    double gamma,
    double theta
);

HALA_EXPORT void hala_value_iteration_set_dynamics(
    hala_value_iteration_t* agent,
    int32_t state,
    int32_t action,
    int32_t next_state,
    double prob,
    double reward
);

HALA_EXPORT void hala_value_iteration_solve(hala_value_iteration_t* agent);
HALA_EXPORT int32_t hala_value_iteration_get_action(
    hala_value_iteration_t* agent,
    int32_t state
);

HALA_EXPORT void hala_value_iteration_destroy(hala_value_iteration_t* agent);

/* ================================================================== */
/*  N-Step Methods                                                     */
/* ================================================================== */

typedef struct {
    int32_t num_states;
    int32_t num_actions;
    double** q_table;           /* [num_states][num_actions] */
    double alpha;               /* Learning rate */
    double gamma;               /* Discount factor */
    int32_t n;                  /* Number of steps */
    hala_exploration_t* exploration;

    /* Circular buffer for n-step updates */
    int32_t* state_buffer;
    int32_t* action_buffer;
    double* reward_buffer;
    int32_t buffer_size;
    int32_t buffer_pos;
} hala_nstep_sarsa_t;

HALA_EXPORT hala_nstep_sarsa_t* hala_nstep_sarsa_create(
    int32_t num_states,
    int32_t num_actions,
    double alpha,
    double gamma,
    int32_t n,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_nstep_sarsa_select_action(
    hala_nstep_sarsa_t* agent,
    int32_t state
);

HALA_EXPORT void hala_nstep_sarsa_update(
    hala_nstep_sarsa_t* agent,
    int32_t state,
    int32_t action,
    double reward,
    int32_t next_state,
    bool done
);

HALA_EXPORT void hala_nstep_sarsa_destroy(hala_nstep_sarsa_t* agent);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_TABULAR_H */
