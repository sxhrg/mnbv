/**
 * env_registry.c - Environment Registry and Factory
 */
#include "hala_rl_envs.h"
#include <string.h>
#include <stdio.h>

hala_env_t* hala_env_make(hala_env_type_t type) {
    switch (type) {
        case HALA_ENV_CARTPOLE:
            return hala_cartpole_create();
        case HALA_ENV_MOUNTAINCAR:
            return hala_mountaincar_create();
        case HALA_ENV_PENDULUM:
            return hala_pendulum_create();
        case HALA_ENV_ACROBOT:
            return hala_acrobot_create();
        case HALA_ENV_LUNARLANDER:
            return hala_lunarlander_create();
        case HALA_ENV_REACHER:
            return hala_reacher_create();
        case HALA_ENV_PUSHER:
            return hala_pusher_create();
        case HALA_ENV_HUMANOID:
            return hala_humanoid_create();
        case HALA_ENV_PONG:
            return hala_pong_create();
        case HALA_ENV_BREAKOUT:
            return hala_breakout_create();
        case HALA_ENV_COOPERATIVE_NAVIGATION:
            return hala_cooperative_navigation_create(3);
        default:
            return NULL;
    }
}

hala_env_t* hala_env_make_by_name(const char* name) {
    if (strcmp(name, "CartPole-v1") == 0) {
        return hala_env_make(HALA_ENV_CARTPOLE);
    } else if (strcmp(name, "MountainCar-v0") == 0) {
        return hala_env_make(HALA_ENV_MOUNTAINCAR);
    } else if (strcmp(name, "Pendulum-v1") == 0) {
        return hala_env_make(HALA_ENV_PENDULUM);
    } else if (strcmp(name, "Acrobot-v1") == 0) {
        return hala_env_make(HALA_ENV_ACROBOT);
    } else if (strcmp(name, "LunarLander-v2") == 0) {
        return hala_env_make(HALA_ENV_LUNARLANDER);
    } else if (strcmp(name, "Reacher-v2") == 0) {
        return hala_env_make(HALA_ENV_REACHER);
    } else if (strcmp(name, "Pusher-v2") == 0) {
        return hala_env_make(HALA_ENV_PUSHER);
    } else if (strcmp(name, "Humanoid-v2") == 0) {
        return hala_env_make(HALA_ENV_HUMANOID);
    } else if (strcmp(name, "Pong-v0") == 0) {
        return hala_env_make(HALA_ENV_PONG);
    } else if (strcmp(name, "Breakout-v0") == 0) {
        return hala_env_make(HALA_ENV_BREAKOUT);
    } else if (strcmp(name, "CooperativeNavigation-v0") == 0) {
        return hala_env_make(HALA_ENV_COOPERATIVE_NAVIGATION);
    }
    return NULL;
}

void hala_env_destroy_by_type(hala_env_t* env, hala_env_type_t type) {
    if (!env) return;

    switch (type) {
        case HALA_ENV_CARTPOLE:
            hala_cartpole_destroy(env);
            break;
        case HALA_ENV_MOUNTAINCAR:
            hala_mountaincar_destroy(env);
            break;
        case HALA_ENV_PENDULUM:
            hala_pendulum_destroy(env);
            break;
        case HALA_ENV_ACROBOT:
            hala_acrobot_destroy(env);
            break;
        case HALA_ENV_LUNARLANDER:
            hala_lunarlander_destroy(env);
            break;
        case HALA_ENV_REACHER:
            hala_reacher_destroy(env);
            break;
        case HALA_ENV_PUSHER:
            hala_pusher_destroy(env);
            break;
        case HALA_ENV_HUMANOID:
            hala_humanoid_destroy(env);
            break;
        case HALA_ENV_PONG:
            hala_pong_destroy(env);
            break;
        case HALA_ENV_BREAKOUT:
            hala_breakout_destroy(env);
            break;
        case HALA_ENV_COOPERATIVE_NAVIGATION:
            hala_cooperative_navigation_destroy(env);
            break;
        default:
            break;
    }
}

void hala_env_print_info(hala_env_t* env) {
    printf("Environment Information:\n");
    printf("  Observation Space: ");
    if (env->observation_space->type == HALA_SPACE_DISCRETE) {
        printf("Discrete(%d)\n", env->observation_space->n);
    } else if (env->observation_space->type == HALA_SPACE_BOX) {
        printf("Box(");
        for (int i = 0; i < env->observation_space->ndim; i++) {
            printf("%d", env->observation_space->shape[i]);
            if (i < env->observation_space->ndim - 1) printf(", ");
        }
        printf(")\n");
    }

    printf("  Action Space: ");
    if (env->action_space->type == HALA_SPACE_DISCRETE) {
        printf("Discrete(%d)\n", env->action_space->n);
    } else if (env->action_space->type == HALA_SPACE_BOX) {
        printf("Box(");
        for (int i = 0; i < env->action_space->ndim; i++) {
            printf("%d", env->action_space->shape[i]);
            if (i < env->action_space->ndim - 1) printf(", ");
        }
        printf(")\n");
    }
}

void hala_env_test_random_policy(hala_env_t* env, int32_t num_episodes) {
    printf("Testing random policy for %d episodes...\n", num_episodes);

    for (int ep = 0; ep < num_episodes; ep++) {
        hala_array_t* obs = env->reset(env, ep);
        double total_reward = 0.0;
        int steps = 0;
        bool done = false;

        while (!done && steps < 1000) {
            hala_array_t* action = env->sample_action(env);
            hala_step_result_t* result = env->step(env, action);

            total_reward += result->reward;
            done = result->done;
            steps++;

            hala_array_destroy(action);
            hala_array_destroy(obs);
            obs = result->observation;
            free(result);
        }

        printf("  Episode %d: reward=%.2f, steps=%d\n", ep + 1, total_reward, steps);
        hala_array_destroy(obs);
    }
}
