/**
 * knowledge_graph.c - Knowledge Graph Construction & Query
 *
 * Implements:
 * - Entity management
 * - Triple storage (subject-relation-object)
 * - Basic graph queries
 */

#include "hala_nlp.h"
#include "hala_memory.h"
#include <string.h>

typedef struct {
    int32_t id;
    char* name;
    hala_ner_type_t type;
} kg_entity_internal_t;

typedef struct {
    int32_t subject_id;
    int32_t object_id;
    char* relation;
    float weight;
} kg_triple_internal_t;

struct hala_knowledge_graph {
    kg_entity_internal_t* entities;
    size_t entity_count;
    size_t entity_capacity;

    kg_triple_internal_t* triples;
    size_t triple_count;
    size_t triple_capacity;

    hala_ctx_t* ctx;
};

hala_status_t hala_knowledge_graph_create(
    hala_knowledge_graph_t** out_kg,
    hala_ctx_t* ctx)
{
    if (!out_kg) {
        return HALA_ERR_NULL_PTR;
    }

    hala_knowledge_graph_t* kg = (hala_knowledge_graph_t*)hala_malloc(sizeof(hala_knowledge_graph_t));
    if (!kg) {
        return HALA_ERR_ALLOC;
    }

    kg->entities = NULL;
    kg->entity_count = 0;
    kg->entity_capacity = 0;

    kg->triples = NULL;
    kg->triple_count = 0;
    kg->triple_capacity = 0;

    kg->ctx = ctx;

    *out_kg = kg;
    return HALA_OK;
}

hala_status_t hala_knowledge_graph_destroy(hala_knowledge_graph_t* kg) {
    if (!kg) {
        return HALA_ERR_NULL_PTR;
    }

    if (kg->entities) {
        for (size_t i = 0; i < kg->entity_count; i++) {
            if (kg->entities[i].name) {
                hala_free(kg->entities[i].name);
            }
        }
        hala_free(kg->entities);
    }

    if (kg->triples) {
        for (size_t i = 0; i < kg->triple_count; i++) {
            if (kg->triples[i].relation) {
                hala_free(kg->triples[i].relation);
            }
        }
        hala_free(kg->triples);
    }

    hala_free(kg);
    return HALA_OK;
}

hala_status_t hala_kg_add_entity(
    hala_knowledge_graph_t* kg,
    const hala_kg_entity_t* entity,
    hala_ctx_t* ctx)
{
    if (!kg || !entity || !entity->name) {
        return HALA_ERR_NULL_PTR;
    }

    /* Check if entity already exists */
    for (size_t i = 0; i < kg->entity_count; i++) {
        if (kg->entities[i].id == entity->id) {
            return HALA_ERR_INVALID_ARG;
        }
    }

    /* Expand capacity if needed */
    if (kg->entity_count >= kg->entity_capacity) {
        size_t new_capacity = kg->entity_capacity == 0 ? 16 : kg->entity_capacity * 2;
        kg_entity_internal_t* new_entities = (kg_entity_internal_t*)hala_realloc(
            kg->entities, new_capacity * sizeof(kg_entity_internal_t));
        if (!new_entities) {
            return HALA_ERR_ALLOC;
        }
        kg->entities = new_entities;
        kg->entity_capacity = new_capacity;
    }

    /* Copy entity name */
    size_t name_len = strlen(entity->name);
    char* name_copy = (char*)hala_malloc(name_len + 1);
    if (!name_copy) {
        return HALA_ERR_ALLOC;
    }
    memcpy(name_copy, entity->name, name_len + 1);

    /* Add entity */
    kg_entity_internal_t* e = &kg->entities[kg->entity_count];
    e->id = entity->id;
    e->name = name_copy;
    e->type = entity->type;

    kg->entity_count++;

    return HALA_OK;
}

hala_status_t hala_kg_add_triple(
    hala_knowledge_graph_t* kg,
    const hala_kg_triple_t* triple,
    hala_ctx_t* ctx)
{
    if (!kg || !triple || !triple->relation) {
        return HALA_ERR_NULL_PTR;
    }

    /* Verify entities exist */
    int subject_found = 0, object_found = 0;
    for (size_t i = 0; i < kg->entity_count; i++) {
        if (kg->entities[i].id == triple->subject_id) subject_found = 1;
        if (kg->entities[i].id == triple->object_id) object_found = 1;
    }

    if (!subject_found || !object_found) {
        return HALA_ERR_INVALID_ARG;
    }

    /* Expand capacity if needed */
    if (kg->triple_count >= kg->triple_capacity) {
        size_t new_capacity = kg->triple_capacity == 0 ? 32 : kg->triple_capacity * 2;
        kg_triple_internal_t* new_triples = (kg_triple_internal_t*)hala_realloc(
            kg->triples, new_capacity * sizeof(kg_triple_internal_t));
        if (!new_triples) {
            return HALA_ERR_ALLOC;
        }
        kg->triples = new_triples;
        kg->triple_capacity = new_capacity;
    }

    /* Copy relation string */
    size_t rel_len = strlen(triple->relation);
    char* rel_copy = (char*)hala_malloc(rel_len + 1);
    if (!rel_copy) {
        return HALA_ERR_ALLOC;
    }
    memcpy(rel_copy, triple->relation, rel_len + 1);

    /* Add triple */
    kg_triple_internal_t* t = &kg->triples[kg->triple_count];
    t->subject_id = triple->subject_id;
    t->object_id = triple->object_id;
    t->relation = rel_copy;
    t->weight = triple->weight;

    kg->triple_count++;

    return HALA_OK;
}

hala_status_t hala_kg_query(
    hala_knowledge_graph_t* kg,
    int32_t entity_id,
    const char* relation,
    hala_kg_entity_t** out_entities, size_t* out_count,
    hala_ctx_t* ctx)
{
    if (!kg || !out_entities || !out_count) {
        return HALA_ERR_NULL_PTR;
    }

    /* Count matching triples */
    size_t match_count = 0;
    for (size_t i = 0; i < kg->triple_count; i++) {
        if (kg->triples[i].subject_id == entity_id) {
            if (!relation || strcmp(kg->triples[i].relation, relation) == 0) {
                match_count++;
            }
        }
    }

    if (match_count == 0) {
        *out_entities = NULL;
        *out_count = 0;
        return HALA_OK;
    }

    /* Allocate result array */
    hala_kg_entity_t* results = (hala_kg_entity_t*)hala_malloc(match_count * sizeof(hala_kg_entity_t));
    if (!results) {
        return HALA_ERR_ALLOC;
    }

    /* Collect matching entities */
    size_t result_idx = 0;
    for (size_t i = 0; i < kg->triple_count; i++) {
        if (kg->triples[i].subject_id == entity_id) {
            if (!relation || strcmp(kg->triples[i].relation, relation) == 0) {
                int32_t obj_id = kg->triples[i].object_id;

                /* Find entity details */
                for (size_t j = 0; j < kg->entity_count; j++) {
                    if (kg->entities[j].id == obj_id) {
                        results[result_idx].id = kg->entities[j].id;
                        results[result_idx].name = kg->entities[j].name;
                        results[result_idx].type = kg->entities[j].type;
                        result_idx++;
                        break;
                    }
                }
            }
        }
    }

    *out_entities = results;
    *out_count = result_idx;

    return HALA_OK;
}
