/**
 * test_cartpole.c - CartPole Environment Test
 */
#include "../hala_rl_envs.h"
#include <stdio.h>

int main(void) {
    printf("=== CartPole Environment Test ===\n\n");

    /* Create environment */
    hala_env_t* env = hala_env_make_by_name("CartPole-v1");
    if (!env) {
        printf("Failed to create environment\n");
        return 1;
    }

    /* Print environment info */
    hala_env_print_info(env);
    printf("\n");

    /* Test random policy */
    hala_env_test_random_policy(env, 5);

    /* Cleanup */
    hala_env_destroy_by_type(env, HALA_ENV_CARTPOLE);

    printf("\nTest completed successfully!\n");
    return 0;
}
