/**
 * hala_graph.c - Compute graph capture, execution planning, optimization & tracing
 *
 * Topic 02: Compute Graph & Execution Graph
 *
 * Pure C11, no external dependencies.
 * Copyright (c) HaLa Project
 */
#define HALA_BUILDING
#include "hala_graph.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

/* ================================================================== */
/*  Internal constants                                                 */
/* ================================================================== */

#define GRAPH_INITIAL_CAP   64
#define GRAPH_MAX_NODES     8192
#define TRACE_INITIAL_CAP   256

#define GRAPH_MAGIC         0x48414C47U
#define GRAPH_VERSION       1

/* ================================================================== */
/*  Internal helpers                                                   */
/* ================================================================== */

static int64_t shape_numel(const int64_t* shape, int32_t ndim)
{
    if (ndim <= 0) return 1;
    int64_t n = 1;
    for (int32_t i = 0; i < ndim; i++)
        n *= shape[i];
    return n;
}

static int64_t estimate_tensor_bytes(const int64_t* shape, int32_t ndim,
                                      hala_dtype_t dtype)
{
    return shape_numel(shape, ndim) * (int64_t)hala_dtype_size(dtype);
}

static int64_t estimate_node_flops(const hala_graph_node_t* node)
{
    int64_t numel = shape_numel(node->shape, node->ndim);
    switch (node->op_type) {
    case HALA_OP_ADD: case HALA_OP_SUB: case HALA_OP_NEG: case HALA_OP_ABS:
        return numel;
    case HALA_OP_MUL: case HALA_OP_DIV:
        return numel * 2;
    case HALA_OP_POW:
        return numel * 10;
    case HALA_OP_MATMUL:
        return numel * 2;
    case HALA_OP_SUM: case HALA_OP_MEAN:
        return numel;
    case HALA_OP_RELU:
        return numel;
    case HALA_OP_SIGMOID:
        return numel * 4;
    case HALA_OP_TANH:
        return numel * 5;
    case HALA_OP_GELU:
        return numel * 8;
    case HALA_OP_SOFTMAX:
        return numel * 5;
    case HALA_OP_EXP: case HALA_OP_LOG: case HALA_OP_SQRT:
        return numel * 8;
    case HALA_OP_RESHAPE: case HALA_OP_TRANSPOSE: case HALA_OP_SLICE:
        return 0;
    case HALA_OP_LEAF:
        return 0;
    default:
        return numel;
    }
}

/* ================================================================== */
/*  1. Compute Graph - Capture internals                               */
/* ================================================================== */

typedef struct {
    hala_tensor_t*  tensors[GRAPH_MAX_NODES];
    int32_t         node_ids[GRAPH_MAX_NODES];
    int32_t         count;
} capture_map_t;

static int32_t capture_map_find(const capture_map_t* map, const hala_tensor_t* t)
{
    for (int32_t i = 0; i < map->count; i++) {
        if (map->tensors[i] == t)
            return map->node_ids[i];
    }
    return -1;
}

static void capture_map_insert(capture_map_t* map, hala_tensor_t* t, int32_t id)
{
    if (map->count < GRAPH_MAX_NODES) {
        map->tensors[map->count]  = t;
        map->node_ids[map->count] = id;
        map->count++;
    }
}

static bool graph_ensure_capacity(hala_compute_graph_t* g)
{
    if (g->num_nodes < g->capacity) return true;
    int32_t new_cap = g->capacity * 2;
    if (new_cap < GRAPH_INITIAL_CAP) new_cap = GRAPH_INITIAL_CAP;
    hala_graph_node_t* nn = (hala_graph_node_t*)hala_alloc(
        (size_t)new_cap * sizeof(hala_graph_node_t));
    if (!nn) return false;
    if (g->nodes) {
        memcpy(nn, g->nodes, (size_t)g->num_nodes * sizeof(hala_graph_node_t));
        hala_free(g->nodes);
    }
    g->nodes    = nn;
    g->capacity = new_cap;
    return true;
}

static int32_t capture_dfs(hala_compute_graph_t* g, capture_map_t* map,
                            hala_tensor_t* t)
{
    if (!t) return -1;
    int32_t existing = capture_map_find(map, t);
    if (existing >= 0) return existing;
    if (g->num_nodes >= GRAPH_MAX_NODES) return -1;

    if (!t->grad_fn) {
        /* Leaf node */
        if (!graph_ensure_capacity(g)) return -1;
        int32_t id = g->num_nodes;
        hala_graph_node_t* node = &g->nodes[id];
        memset(node, 0, sizeof(*node));
        node->id            = id;
        node->op_type       = HALA_OP_LEAF;
        node->is_leaf       = true;
        node->requires_grad = t->requires_grad;
        node->num_inputs    = 0;
        if (t->data) {
            node->ndim  = t->data->ndim;
            node->dtype = t->data->dtype;
            for (int32_t d = 0; d < t->data->ndim && d < HALA_MAX_NDIM; d++)
                node->shape[d] = t->data->shape[d];
        }
        g->num_nodes++;
        capture_map_insert(map, t, id);
        return id;
    }

    /* Non-leaf: capture inputs first (post-order) */
    hala_grad_fn_t* fn = t->grad_fn;
    int32_t input_ids[HALA_AUTOGRAD_MAX_INPUTS];
    int32_t num_inputs = fn->num_inputs;
    for (int32_t i = 0; i < num_inputs; i++)
        input_ids[i] = capture_dfs(g, map, fn->inputs[i]);

    if (!graph_ensure_capacity(g)) return -1;
    int32_t id = g->num_nodes;
    hala_graph_node_t* node = &g->nodes[id];
    memset(node, 0, sizeof(*node));
    node->id            = id;
    node->op_type       = fn->op_type;
    node->is_leaf       = false;
    node->requires_grad = t->requires_grad;
    node->num_inputs    = num_inputs;
    for (int32_t i = 0; i < num_inputs; i++)
        node->input_ids[i] = input_ids[i];
    if (t->data) {
        node->ndim  = t->data->ndim;
        node->dtype = t->data->dtype;
        for (int32_t d = 0; d < t->data->ndim && d < HALA_MAX_NDIM; d++)
            node->shape[d] = t->data->shape[d];
    }
    g->num_nodes++;
    capture_map_insert(map, t, id);
    return id;
}

/* ================================================================== */
/*  1. Compute Graph - Public API                                      */
/* ================================================================== */

hala_compute_graph_t* hala_graph_capture(hala_tensor_t* output)
{
    if (!output) return NULL;
    hala_compute_graph_t* g = (hala_compute_graph_t*)hala_calloc(
        1, sizeof(hala_compute_graph_t));
    if (!g) return NULL;
    capture_map_t* map = (capture_map_t*)hala_calloc(1, sizeof(capture_map_t));
    if (!map) { hala_free(g); return NULL; }

    int32_t root_id = capture_dfs(g, map, output);
    hala_free(map);

    if (root_id < 0) {
        hala_graph_destroy(g);
        return NULL;
    }
    g->total_flops_estimate  = hala_graph_estimate_flops(g);
    g->total_memory_estimate = hala_graph_estimate_memory(g);
    return g;
}

void hala_graph_destroy(hala_compute_graph_t* g)
{
    if (!g) return;
    if (g->nodes) hala_free(g->nodes);
    hala_free(g);
}

int32_t hala_graph_num_nodes(const hala_compute_graph_t* g)
{
    return g ? g->num_nodes : 0;
}

int32_t hala_graph_num_leaves(const hala_compute_graph_t* g)
{
    if (!g) return 0;
    int32_t count = 0;
    for (int32_t i = 0; i < g->num_nodes; i++)
        if (g->nodes[i].is_leaf) count++;
    return count;
}

int64_t hala_graph_estimate_flops(const hala_compute_graph_t* g)
{
    if (!g) return 0;
    int64_t total = 0;
    for (int32_t i = 0; i < g->num_nodes; i++)
        total += estimate_node_flops(&g->nodes[i]);
    return total;
}

int64_t hala_graph_estimate_memory(const hala_compute_graph_t* g)
{
    if (!g) return 0;
    int64_t total = 0;
    for (int32_t i = 0; i < g->num_nodes; i++)
        total += estimate_tensor_bytes(g->nodes[i].shape,
                                        g->nodes[i].ndim,
                                        g->nodes[i].dtype);
    return total;
}

/* ================================================================== */
/*  1. Compute Graph - Print                                           */
/* ================================================================== */

void hala_graph_print(const hala_compute_graph_t* g)
{
    if (!g) { printf("ComputeGraph(NULL)\n"); return; }

    printf("=== ComputeGraph: %d nodes, %d leaves ===\n",
           g->num_nodes, hala_graph_num_leaves(g));
    printf("  Estimated FLOPs:  %lld\n", (long long)g->total_flops_estimate);
    printf("  Estimated Memory: %lld bytes\n", (long long)g->total_memory_estimate);
    printf("---\n");

    for (int32_t i = 0; i < g->num_nodes; i++) {
        const hala_graph_node_t* n = &g->nodes[i];
        printf("  [%3d] %-12s shape=(", n->id, hala_op_type_name(n->op_type));
        for (int32_t d = 0; d < n->ndim; d++) {
            if (d > 0) printf(",");
            printf("%lld", (long long)n->shape[d]);
        }
        printf(") dtype=%s", hala_dtype_name(n->dtype));
        if (n->num_inputs > 0) {
            printf(" inputs=[");
            for (int32_t j = 0; j < n->num_inputs; j++) {
                if (j > 0) printf(",");
                printf("%d", n->input_ids[j]);
            }
            printf("]");
        }
        if (n->is_leaf) printf(" [leaf]");
        if (n->requires_grad) printf(" [grad]");
        printf("\n");
    }
    printf("===\n");
}

/* ================================================================== */
/*  1. Compute Graph - DOT export                                      */
/* ================================================================== */

hala_status_t hala_graph_to_dot(const hala_compute_graph_t* g,
                                 char* buf, int32_t buf_size)
{
    if (!g || !buf || buf_size <= 0) return HALA_ERR_NULL_PTR;

    int32_t pos = 0;
    int32_t rem = buf_size - 1;

#define DOT_APPEND(...) do {                                        \
    int w_ = snprintf(buf + pos, (size_t)rem, __VA_ARGS__);        \
    if (w_ < 0 || w_ >= rem) {                                     \
        buf[buf_size - 1] = '\0';                                   \
        return HALA_ERR_INVALID_ARG;                                \
    }                                                               \
    pos += w_; rem -= w_;                                           \
} while(0)

    DOT_APPEND("digraph ComputeGraph {\n");
    DOT_APPEND("  rankdir=TB;\n");
    DOT_APPEND("  node [shape=record];\n\n");

    for (int32_t i = 0; i < g->num_nodes; i++) {
        const hala_graph_node_t* n = &g->nodes[i];
        char shp[128];
        int32_t sp = 0;
        sp += snprintf(shp + sp, sizeof(shp) - (size_t)sp, "(");
        for (int32_t d = 0; d < n->ndim; d++) {
            if (d > 0)
                sp += snprintf(shp + sp, sizeof(shp) - (size_t)sp, ",");
            sp += snprintf(shp + sp, sizeof(shp) - (size_t)sp,
                           "%lld", (long long)n->shape[d]);
        }
        snprintf(shp + sp, sizeof(shp) - (size_t)sp, ")");

        const char* color = n->is_leaf ? "lightblue" : "lightyellow";
        if (n->requires_grad && n->is_leaf) color = "lightgreen";

        DOT_APPEND("  n%d [label=\"{%s (#%d)|%s %s}\" "
                    "style=filled fillcolor=%s];\n",
                    n->id, hala_op_type_name(n->op_type), n->id,
                    shp, hala_dtype_name(n->dtype), color);
    }

    DOT_APPEND("\n");

    for (int32_t i = 0; i < g->num_nodes; i++) {
        const hala_graph_node_t* n = &g->nodes[i];
        for (int32_t j = 0; j < n->num_inputs; j++) {
            if (n->input_ids[j] >= 0)
                DOT_APPEND("  n%d -> n%d;\n", n->input_ids[j], n->id);
        }
    }

    DOT_APPEND("}\n");
#undef DOT_APPEND

    buf[pos] = '\0';
    return HALA_OK;
}

/* ================================================================== */
/*  1. Compute Graph - Binary serialization                            */
/* ================================================================== */

static int32_t graph_node_serial_size(void)
{
    /* id(4) + op(4) + ndim(4) + shape(8*MAX_NDIM) + dtype(4)
       + num_inputs(4) + input_ids(4*MAX_INPUTS) + is_leaf(1) + req_grad(1) */
    return 4 + 4 + 4 + (8 * HALA_MAX_NDIM) + 4 + 4
         + (4 * HALA_AUTOGRAD_MAX_INPUTS) + 1 + 1;
}

hala_status_t hala_graph_serialize(const hala_compute_graph_t* g,
                                    void* buf, int32_t buf_size,
                                    int32_t* out_size)
{
    if (!g || !buf || !out_size) return HALA_ERR_NULL_PTR;

    int32_t hdr  = 28; /* magic(4)+ver(4)+num_nodes(4)+flops(8)+mem(8) */
    int32_t nsz  = graph_node_serial_size();
    int32_t need = hdr + nsz * g->num_nodes;

    if (buf_size < need) { *out_size = need; return HALA_ERR_INVALID_ARG; }

    uint8_t* p = (uint8_t*)buf;
    uint32_t magic = GRAPH_MAGIC;  memcpy(p, &magic, 4);            p += 4;
    uint32_t ver   = GRAPH_VERSION; memcpy(p, &ver, 4);             p += 4;
    memcpy(p, &g->num_nodes, 4);                                    p += 4;
    memcpy(p, &g->total_flops_estimate, 8);                         p += 8;
    memcpy(p, &g->total_memory_estimate, 8);                        p += 8;

    for (int32_t i = 0; i < g->num_nodes; i++) {
        const hala_graph_node_t* n = &g->nodes[i];
        memcpy(p, &n->id, 4);                                      p += 4;
        int32_t op = (int32_t)n->op_type;
        memcpy(p, &op, 4);                                         p += 4;
        memcpy(p, &n->ndim, 4);                                    p += 4;
        memcpy(p, n->shape, 8 * HALA_MAX_NDIM);                    p += 8 * HALA_MAX_NDIM;
        int32_t dt = (int32_t)n->dtype;
        memcpy(p, &dt, 4);                                         p += 4;
        memcpy(p, &n->num_inputs, 4);                              p += 4;
        memcpy(p, n->input_ids, 4 * HALA_AUTOGRAD_MAX_INPUTS);     p += 4 * HALA_AUTOGRAD_MAX_INPUTS;
        *p++ = n->is_leaf       ? 1 : 0;
        *p++ = n->requires_grad ? 1 : 0;
    }

    *out_size = need;
    return HALA_OK;
}

hala_compute_graph_t* hala_graph_deserialize(const void* buf, int32_t buf_size)
{
    if (!buf || buf_size < 28) return NULL;
    const uint8_t* p = (const uint8_t*)buf;

    uint32_t magic; memcpy(&magic, p, 4); p += 4;
    if (magic != GRAPH_MAGIC) return NULL;
    uint32_t ver;   memcpy(&ver, p, 4);   p += 4;
    if (ver != GRAPH_VERSION) return NULL;

    int32_t num_nodes; memcpy(&num_nodes, p, 4); p += 4;
    if (num_nodes < 0 || num_nodes > GRAPH_MAX_NODES) return NULL;

    int64_t flops, mem_est;
    memcpy(&flops, p, 8);   p += 8;
    memcpy(&mem_est, p, 8); p += 8;

    int32_t nsz = graph_node_serial_size();
    if (buf_size < 28 + nsz * num_nodes) return NULL;

    hala_compute_graph_t* g = (hala_compute_graph_t*)hala_calloc(
        1, sizeof(hala_compute_graph_t));
    if (!g) return NULL;
    g->num_nodes = num_nodes;
    g->capacity  = num_nodes;
    g->total_flops_estimate  = flops;
    g->total_memory_estimate = mem_est;

    if (num_nodes > 0) {
        g->nodes = (hala_graph_node_t*)hala_alloc(
            (size_t)num_nodes * sizeof(hala_graph_node_t));
        if (!g->nodes) { hala_free(g); return NULL; }
    }

    for (int32_t i = 0; i < num_nodes; i++) {
        hala_graph_node_t* n = &g->nodes[i];
        memset(n, 0, sizeof(*n));
        memcpy(&n->id, p, 4);                                      p += 4;
        int32_t op; memcpy(&op, p, 4);                             p += 4;
        n->op_type = (hala_op_type_t)op;
        memcpy(&n->ndim, p, 4);                                    p += 4;
        memcpy(n->shape, p, 8 * HALA_MAX_NDIM);                    p += 8 * HALA_MAX_NDIM;
        int32_t dt; memcpy(&dt, p, 4);                             p += 4;
        n->dtype = (hala_dtype_t)dt;
        memcpy(&n->num_inputs, p, 4);                              p += 4;
        memcpy(n->input_ids, p, 4 * HALA_AUTOGRAD_MAX_INPUTS);     p += 4 * HALA_AUTOGRAD_MAX_INPUTS;
        n->is_leaf       = (*p++ != 0);
        n->requires_grad = (*p++ != 0);
    }
    return g;
}

/* ================================================================== */
/*  2. Execution Plan                                                  */
/* ================================================================== */

static bool op_can_inplace(hala_op_type_t op)
{
    switch (op) {
    case HALA_OP_ADD: case HALA_OP_SUB: case HALA_OP_MUL: case HALA_OP_DIV:
    case HALA_OP_NEG: case HALA_OP_RELU: case HALA_OP_SIGMOID:
    case HALA_OP_TANH: case HALA_OP_GELU: case HALA_OP_EXP:
    case HALA_OP_LOG: case HALA_OP_SQRT: case HALA_OP_ABS:
        return true;
    default:
        return false;
    }
}

static int32_t count_consumers(const hala_compute_graph_t* g, int32_t id)
{
    int32_t count = 0;
    for (int32_t i = 0; i < g->num_nodes; i++) {
        const hala_graph_node_t* n = &g->nodes[i];
        for (int32_t j = 0; j < n->num_inputs; j++) {
            if (n->input_ids[j] == id)
                count++;
        }
    }
    return count;
}

static bool shapes_match(const hala_graph_node_t* a, const hala_graph_node_t* b)
{
    if (a->ndim != b->ndim || a->dtype != b->dtype) return false;
    for (int32_t d = 0; d < a->ndim; d++) {
        if (a->shape[d] != b->shape[d]) return false;
    }
    return true;
}

hala_exec_plan_t* hala_exec_plan_create(const hala_compute_graph_t* g)
{
    if (!g || g->num_nodes == 0) return NULL;

    hala_exec_plan_t* plan = (hala_exec_plan_t*)hala_calloc(
        1, sizeof(hala_exec_plan_t));
    if (!plan) return NULL;

    plan->num_steps = g->num_nodes;
    plan->steps = (hala_exec_step_t*)hala_calloc(
        (size_t)plan->num_steps, sizeof(hala_exec_step_t));
    if (!plan->steps) { hala_free(plan); return NULL; }

    int32_t* consumers = (int32_t*)hala_calloc((size_t)g->num_nodes, sizeof(int32_t));
    if (!consumers) { hala_free(plan->steps); hala_free(plan); return NULL; }
    for (int32_t i = 0; i < g->num_nodes; i++)
        consumers[i] = count_consumers(g, i);

    int32_t* remaining = (int32_t*)hala_calloc((size_t)g->num_nodes, sizeof(int32_t));
    if (!remaining) {
        hala_free(consumers); hala_free(plan->steps); hala_free(plan); return NULL;
    }
    memcpy(remaining, consumers, (size_t)g->num_nodes * sizeof(int32_t));

    /* Free buffer pool */
    int32_t* free_pool = (int32_t*)hala_alloc(
        (size_t)g->num_nodes * sizeof(int32_t));
    int32_t free_count = 0;
    if (!free_pool) {
        hala_free(remaining); hala_free(consumers);
        hala_free(plan->steps); hala_free(plan);
        return NULL;
    }

    int64_t current_mem = 0, peak_mem = 0, total_flops = 0;

    for (int32_t i = 0; i < g->num_nodes; i++) {
        const hala_graph_node_t* node = &g->nodes[i];
        hala_exec_step_t* step = &plan->steps[i];

        step->node_id           = node->id;
        step->can_inplace       = false;
        step->reuse_buffer_from = -1;

        int64_t node_bytes = estimate_tensor_bytes(
            node->shape, node->ndim, node->dtype);
        total_flops += estimate_node_flops(node);

        /* In-place check */
        if (op_can_inplace(node->op_type) && node->num_inputs >= 1) {
            int32_t inp0 = node->input_ids[0];
            if (inp0 >= 0 && inp0 < g->num_nodes) {
                if (shapes_match(node, &g->nodes[inp0]) &&
                    remaining[inp0] == 1) {
                    step->can_inplace       = true;
                    step->reuse_buffer_from = inp0;
                }
            }
        }

        /* Buffer reuse from free pool */
        if (!step->can_inplace && !node->is_leaf) {
            for (int32_t f = 0; f < free_count; f++) {
                int32_t cand = free_pool[f];
                if (cand >= 0 && cand < g->num_nodes &&
                    shapes_match(node, &g->nodes[cand])) {
                    step->reuse_buffer_from = cand;
                    free_pool[f] = free_pool[--free_count];
                    break;
                }
            }
        }

        /* Memory tracking */
        if (step->reuse_buffer_from < 0) {
            current_mem += node_bytes;
            if (current_mem > peak_mem) peak_mem = current_mem;
        }

        /* Release consumed input buffers */
        for (int32_t j = 0; j < node->num_inputs; j++) {
            int32_t inp = node->input_ids[j];
            if (inp >= 0 && inp < g->num_nodes) {
                remaining[inp]--;
                if (remaining[inp] <= 0 &&
                    !(step->can_inplace && inp == node->input_ids[0])) {
                    free_pool[free_count++] = inp;
                    int64_t freed = estimate_tensor_bytes(
                        g->nodes[inp].shape, g->nodes[inp].ndim,
                        g->nodes[inp].dtype);
                    current_mem -= freed;
                    if (current_mem < 0) current_mem = 0;
                }
            }
        }
    }

    plan->peak_memory = peak_mem;
    plan->total_flops = total_flops;

    hala_free(free_pool);
    hala_free(remaining);
    hala_free(consumers);
    return plan;
}

void hala_exec_plan_destroy(hala_exec_plan_t* plan)
{
    if (!plan) return;
    if (plan->steps) hala_free(plan->steps);
    hala_free(plan);
}

void hala_exec_plan_print(const hala_exec_plan_t* plan)
{
    if (!plan) { printf("ExecPlan(NULL)\n"); return; }

    printf("=== ExecutionPlan: %d steps ===\n", plan->num_steps);
    printf("  Peak Memory: %lld bytes\n", (long long)plan->peak_memory);
    printf("  Total FLOPs: %lld\n", (long long)plan->total_flops);
    printf("---\n");

    for (int32_t i = 0; i < plan->num_steps; i++) {
        const hala_exec_step_t* s = &plan->steps[i];
        printf("  step[%3d] node=%d", i, s->node_id);
        if (s->can_inplace)       printf(" INPLACE");
        if (s->reuse_buffer_from >= 0) printf(" reuse_from=%d", s->reuse_buffer_from);
        printf("\n");
    }
    printf("===\n");
}

/* ================================================================== */
/*  3. Graph Optimization                                              */
/* ================================================================== */

static hala_compute_graph_t* graph_clone(const hala_compute_graph_t* src)
{
    if (!src) return NULL;
    hala_compute_graph_t* dst = (hala_compute_graph_t*)hala_calloc(
        1, sizeof(hala_compute_graph_t));
    if (!dst) return NULL;

    dst->num_nodes = src->num_nodes;
    dst->capacity  = src->num_nodes;
    dst->total_flops_estimate  = src->total_flops_estimate;
    dst->total_memory_estimate = src->total_memory_estimate;

    if (src->num_nodes > 0) {
        dst->nodes = (hala_graph_node_t*)hala_alloc(
            (size_t)src->num_nodes * sizeof(hala_graph_node_t));
        if (!dst->nodes) { hala_free(dst); return NULL; }
        memcpy(dst->nodes, src->nodes,
               (size_t)src->num_nodes * sizeof(hala_graph_node_t));
    }
    return dst;
}

static bool node_is_constant(const hala_graph_node_t* n)
{
    return n->is_leaf && !n->requires_grad;
}

static bool node_can_fold(const hala_compute_graph_t* g, const hala_graph_node_t* n)
{
    if (n->is_leaf) return false;
    if (n->num_inputs == 0) return false;
    for (int32_t i = 0; i < n->num_inputs; i++) {
        int32_t inp = n->input_ids[i];
        if (inp < 0 || inp >= g->num_nodes) return false;
        if (!node_is_constant(&g->nodes[inp])) return false;
    }
    return true;
}

static bool ops_can_fuse(hala_op_type_t first, hala_op_type_t second)
{
    /* matmul + add -> fused linear */
    if (first == HALA_OP_MATMUL && second == HALA_OP_ADD) return true;
    /* mul + add -> fma */
    if (first == HALA_OP_MUL    && second == HALA_OP_ADD) return true;
    /* exp + sum -> logsumexp potential */
    if (first == HALA_OP_EXP    && second == HALA_OP_SUM) return true;
    return false;
}

hala_compute_graph_t* hala_graph_optimize(const hala_compute_graph_t* g,
                                           hala_optim_report_t* report)
{
    if (!g) return NULL;

    hala_compute_graph_t* opt = graph_clone(g);
    if (!opt) return NULL;

    int32_t constants_folded = 0;
    int32_t dead_removed     = 0;
    int32_t fusion_opps      = 0;
    int32_t nodes_before     = opt->num_nodes;

    /* --- Pass 1: Constant folding (iterative until stable) --- */
    {
        bool changed = true;
        while (changed) {
            changed = false;
            for (int32_t i = 0; i < opt->num_nodes; i++) {
                if (!opt->nodes[i].is_leaf &&
                    node_can_fold(opt, &opt->nodes[i])) {
                    opt->nodes[i].op_type    = HALA_OP_LEAF;
                    opt->nodes[i].is_leaf    = true;
                    opt->nodes[i].num_inputs = 0;
                    constants_folded++;
                    changed = true;
                }
            }
        }
    }

    /* --- Pass 2: Dead node elimination --- */
    {
        bool* reachable = (bool*)hala_calloc(
            (size_t)opt->num_nodes, sizeof(bool));
        if (reachable && opt->num_nodes > 0) {
            int32_t* queue = (int32_t*)hala_alloc(
                (size_t)opt->num_nodes * sizeof(int32_t));
            if (queue) {
                int32_t head = 0, tail = 0;
                int32_t output_id = opt->num_nodes - 1;
                reachable[output_id] = true;
                queue[tail++] = output_id;

                while (head < tail) {
                    int32_t cur = queue[head++];
                    const hala_graph_node_t* n = &opt->nodes[cur];
                    for (int32_t j = 0; j < n->num_inputs; j++) {
                        int32_t inp = n->input_ids[j];
                        if (inp >= 0 && inp < opt->num_nodes &&
                            !reachable[inp]) {
                            reachable[inp] = true;
                            queue[tail++] = inp;
                        }
                    }
                }
                hala_free(queue);
            }

            for (int32_t i = 0; i < opt->num_nodes; i++) {
                if (!reachable[i]) dead_removed++;
            }

            if (dead_removed > 0) {
                int32_t* id_map = (int32_t*)hala_alloc(
                    (size_t)opt->num_nodes * sizeof(int32_t));
                if (id_map) {
                    int32_t new_count = 0;
                    for (int32_t i = 0; i < opt->num_nodes; i++)
                        id_map[i] = reachable[i] ? new_count++ : -1;

                    int32_t write = 0;
                    for (int32_t i = 0; i < opt->num_nodes; i++) {
                        if (!reachable[i]) continue;
                        if (write != i)
                            opt->nodes[write] = opt->nodes[i];
                        opt->nodes[write].id = write;
                        for (int32_t j = 0; j < opt->nodes[write].num_inputs; j++) {
                            int32_t old_id = opt->nodes[write].input_ids[j];
                            opt->nodes[write].input_ids[j] =
                                (old_id >= 0 && old_id < nodes_before)
                                    ? id_map[old_id] : -1;
                        }
                        write++;
                    }
                    opt->num_nodes = new_count;
                    hala_free(id_map);
                }
            }
            hala_free(reachable);
        }
    }

    /* --- Pass 3: Operator fusion detection --- */
    for (int32_t i = 0; i < opt->num_nodes; i++) {
        const hala_graph_node_t* n = &opt->nodes[i];
        if (n->is_leaf) continue;
        for (int32_t j = 0; j < n->num_inputs; j++) {
            int32_t inp = n->input_ids[j];
            if (inp >= 0 && inp < opt->num_nodes) {
                if (ops_can_fuse(opt->nodes[inp].op_type, n->op_type)) {
                    if (count_consumers(opt, inp) == 1)
                        fusion_opps++;
                }
            }
        }
    }

    opt->total_flops_estimate  = hala_graph_estimate_flops(opt);
    opt->total_memory_estimate = hala_graph_estimate_memory(opt);

    if (report) {
        report->nodes_before         = nodes_before;
        report->nodes_after          = opt->num_nodes;
        report->constants_folded     = constants_folded;
        report->dead_nodes_removed   = dead_removed;
        report->fusion_opportunities = fusion_opps;
    }
    return opt;
}

/* ================================================================== */
/*  4. Schedule Trace                                                  */
/* ================================================================== */

hala_schedule_trace_t* hala_trace_create(void)
{
    hala_schedule_trace_t* trace = (hala_schedule_trace_t*)hala_calloc(
        1, sizeof(hala_schedule_trace_t));
    if (!trace) return NULL;

    trace->capacity = TRACE_INITIAL_CAP;
    trace->entries  = (hala_trace_entry_t*)hala_alloc(
        (size_t)trace->capacity * sizeof(hala_trace_entry_t));
    if (!trace->entries) { hala_free(trace); return NULL; }

    trace->num_entries   = 0;
    trace->total_time_us = 0.0;
    return trace;
}

void hala_trace_destroy(hala_schedule_trace_t* trace)
{
    if (!trace) return;
    if (trace->entries) hala_free(trace->entries);
    hala_free(trace);
}

void hala_trace_record(hala_schedule_trace_t* trace,
                        int32_t node_id,
                        hala_op_type_t op,
                        double time_us,
                        int64_t mem)
{
    if (!trace) return;

    if (trace->num_entries >= trace->capacity) {
        int32_t new_cap = trace->capacity * 2;
        hala_trace_entry_t* ne = (hala_trace_entry_t*)hala_alloc(
            (size_t)new_cap * sizeof(hala_trace_entry_t));
        if (!ne) return;
        memcpy(ne, trace->entries,
               (size_t)trace->num_entries * sizeof(hala_trace_entry_t));
        hala_free(trace->entries);
        trace->entries  = ne;
        trace->capacity = new_cap;
    }

    hala_trace_entry_t* e = &trace->entries[trace->num_entries++];
    e->node_id      = node_id;
    e->op_type      = op;
    e->wall_time_us = time_us;
    e->memory_bytes = mem;
    trace->total_time_us += time_us;
}

void hala_trace_print(const hala_schedule_trace_t* trace)
{
    if (!trace) { printf("ScheduleTrace(NULL)\n"); return; }

    printf("=== ScheduleTrace: %d entries, total %.2f us ===\n",
           trace->num_entries, trace->total_time_us);

    for (int32_t i = 0; i < trace->num_entries; i++) {
        const hala_trace_entry_t* e = &trace->entries[i];
        printf("  [%3d] node=%d %-12s  %.2f us  %lld bytes\n",
               i, e->node_id, hala_op_type_name(e->op_type),
               e->wall_time_us, (long long)e->memory_bytes);
    }

    /* Top-3 hotspots */
    if (trace->num_entries > 0 && trace->total_time_us > 0.0) {
        printf("--- Hotspots ---\n");
        int32_t top[3]   = {-1, -1, -1};
        double  top_t[3] = {0, 0, 0};
        for (int32_t i = 0; i < trace->num_entries; i++) {
            double t = trace->entries[i].wall_time_us;
            if (t > top_t[0]) {
                top[2] = top[1]; top_t[2] = top_t[1];
                top[1] = top[0]; top_t[1] = top_t[0];
                top[0] = i;      top_t[0] = t;
            } else if (t > top_t[1]) {
                top[2] = top[1]; top_t[2] = top_t[1];
                top[1] = i;      top_t[1] = t;
            } else if (t > top_t[2]) {
                top[2] = i;      top_t[2] = t;
            }
        }
        for (int32_t k = 0; k < 3; k++) {
            if (top[k] >= 0) {
                const hala_trace_entry_t* e = &trace->entries[top[k]];
                double pct = (e->wall_time_us / trace->total_time_us) * 100.0;
                printf("  #%d node=%d %-12s  %.2f us (%.1f%%)\n",
                       k + 1, e->node_id, hala_op_type_name(e->op_type),
                       e->wall_time_us, pct);
            }
        }
    }
    printf("===\n");
}

void hala_trace_reset(hala_schedule_trace_t* trace)
{
    if (!trace) return;
    trace->num_entries   = 0;
    trace->total_time_us = 0.0;
}
