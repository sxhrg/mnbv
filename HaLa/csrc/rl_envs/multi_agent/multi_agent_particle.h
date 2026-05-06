/**
 * multi_agent_particle.h - Multi-Agent Particle Environment
 */
#ifndef HALA_RL_MULTI_AGENT_PARTICLE_H
#define HALA_RL_MULTI_AGENT_PARTICLE_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_AGENTS 10
#define MAX_LANDMARKS 10

typedef struct {
    double x, y;
    double vx, vy;
    bool active;
} hala_entity_t;

typedef struct {
    int32_t num_agents;
    int32_t num_landmarks;
    hala_entity_t agents[MAX_AGENTS];
    hala_entity_t landmarks[MAX_LANDMARKS];
    int32_t steps;
    uint64_t seed;
    double dt;
    int32_t max_steps;
    double world_size;
} hala_particle_env_state_t;

hala_env_t* hala_particle_env_create(int32_t num_agents, int32_t num_landmarks);
void hala_particle_env_destroy(hala_env_t* env);

/* Cooperative Navigation */
hala_env_t* hala_cooperative_navigation_create(int32_t num_agents);
void hala_cooperative_navigation_destroy(hala_env_t* env);

/* Predator-Prey */
typedef struct {
    int32_t num_predators;
    int32_t num_prey;
    hala_entity_t predators[MAX_AGENTS];
    hala_entity_t prey[MAX_AGENTS];
    int32_t steps;
    uint64_t seed;
    double dt;
    int32_t max_steps;
    double world_size;
    double catch_radius;
} hala_predator_prey_state_t;

hala_env_t* hala_predator_prey_create(int32_t num_predators, int32_t num_prey);
void hala_predator_prey_destroy(hala_env_t* env);

/* Traffic Simulation */
typedef struct {
    int32_t num_vehicles;
    double positions[MAX_AGENTS];
    double velocities[MAX_AGENTS];
    double target_velocities[MAX_AGENTS];
    int32_t steps;
    uint64_t seed;
    double dt;
    int32_t max_steps;
    double road_length;
    double safe_distance;
} hala_traffic_state_t;

hala_env_t* hala_traffic_create(int32_t num_vehicles);
void hala_traffic_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
