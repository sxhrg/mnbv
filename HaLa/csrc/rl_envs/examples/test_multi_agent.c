/**
 * test_multi_agent.c - Multi-Agent Environment Test
 */
#include "../hala_rl_envs.h"
#include <stdio.h>

int main(void) {
    printf("=== Cooperative Navigation Multi-Agent Test ===\n\n");

    hala_env_t* env = hala_env_make_by_name("CooperativeNavigation-v0");
    if (!env) {
        printf("Failed to create environment\n");
        return 1;
    }

    hala_env_print_info(env);
    printf("\n");

    /* Run one episode */
    printf("Running one episode...\n");
    hala_array_t* obs = env->reset(env, 42);
    double total_reward = 0.0;
    int steps = 0;

    for (int i = 0; i < 100; i++) {
        hala_array_t* action = env->sample_action(env);
        hala_step_result_t* result = env->step(env, action);

        total_reward += result->reward;
        steps++;

        if (i % 20 == 0) {
            printf("  Step %d: reward=%.4f\n", steps, result->reward);
        }

        hala_array_destroy(action);
        hala_array_destroy(obs);
        obs = result->observation;
        free(result);
    }

    printf("\nTotal reward: %.4f, Steps: %d\n", total_reward, steps);

    hala_array_destroy(obs);
    hala_env_destroy_by_type(env, HALA_ENV_COOPERATIVE_NAVIGATION);

    printf("\nTest completed successfully!\n");
    return 0;
}
