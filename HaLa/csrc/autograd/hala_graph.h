/**
 * hala_graph.h - Compute graph capture, execution planning, optimization & tracing
 *
 * Topic 02: "Compute Graph & Execution Graph"
 *
 * Four frozen object types:
 *   1. hala_compute_graph_t  - Static snapshot of a computation graph
 *   2. hala_exec_plan_t      - Topologically-sorted execution plan with memory reuse
 *   3. hala_optim_report_t   - Report from graph optimization passes
 *   4. hala_schedule_trace_t - Runtime profiling trace
 *
 * Depends on hala_autograd.h for tensor / grad_fn / op_type types.
 * C11, no external dependencies.
 *
 * Copyright (c) HaLa Project
 */
#pragma once

#include "hala_autograd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  1. Compute Graph (static snapshot)                                 */
/* ================================================================== */

/**
 * A single node in the captured compute graph.
 *
 * @field id          Unique node id within this graph (0-based)
 * @field op_type     Operation that produced this node
 * @field ndim        Dimensionality of the output tensor
 * @field shape       Output shape (up to HALA_MAX_NDIM)
 * @field dtype       Output data type
 * @field num_inputs  Number of input edges
 * @field input_ids   Node ids of inputs (-1 = external / not in graph)
 * @field is_leaf     True if this node is a user-created leaf tensor
 * @field requires_grad  Whether the original tensor required gradients
 */
typedef struct {
    int32_t         id;
    hala_op_type_t  op_type;
    int32_t         ndim;
    int64_t         shape[HALA_MAX_NDIM];
    hala_dtype_t    dtype;
    int32_t         num_inputs;
    int32_t         input_ids[HALA_AUTOGRAD_MAX_INPUTS];
    bool            is_leaf;
    bool            requires_grad;
} hala_graph_node_t;

/**
 * Captured compute graph - an immutable snapshot of the DAG
 * reachable from a given output tensor.
 *
 * @field nodes                Node array (topologically sorted, leaves first)
 * @field num_nodes            Number of nodes
 * @field capacity             Allocated capacity of nodes array
 * @field total_flops_estimate Estimated total FLOPs (cached)
 * @field total_memory_estimate Estimated total memory in bytes (cached)
 */
typedef struct {
    hala_graph_node_t*  nodes;
    int32_t             num_nodes;
    int32_t             capacity;
    int64_t             total_flops_estimate;
    int64_t             total_memory_estimate;
} hala_compute_graph_t;

/**
 * Capture the compute graph reachable from `output` via grad_fn links.
 * Returns a newly allocated graph (caller owns). NULL on failure.
 */
HALA_EXPORT hala_compute_graph_t* hala_graph_capture(hala_tensor_t* output);

/** Free a captured compute graph and all its nodes. */
HALA_EXPORT void hala_graph_destroy(hala_compute_graph_t* g);

/** Print a human-readable summary of the graph to stdout. */
HALA_EXPORT void hala_graph_print(const hala_compute_graph_t* g);

/**
 * Serialize the graph to Graphviz DOT format.
 * Writes at most buf_size-1 chars into buf (always NUL-terminated).
 * Returns HALA_OK on success, HALA_ERR_INVALID_ARG if buffer too small.
 */
HALA_EXPORT hala_status_t hala_graph_to_dot(const hala_compute_graph_t* g,
                                             char* buf, int32_t buf_size);

/** Number of nodes in the graph. */
HALA_EXPORT int32_t hala_graph_num_nodes(const hala_compute_graph_t* g);

/** Number of leaf nodes (no inputs within the graph). */
HALA_EXPORT int32_t hala_graph_num_leaves(const hala_compute_graph_t* g);

/** Estimated total FLOPs for the entire graph. */
HALA_EXPORT int64_t hala_graph_estimate_flops(const hala_compute_graph_t* g);

/** Estimated total memory (bytes) for all intermediate + output tensors. */
HALA_EXPORT int64_t hala_graph_estimate_memory(const hala_compute_graph_t* g);

/**
 * Serialize the graph to a binary buffer.
 * Writes at most buf_size bytes. Sets *out_size to actual bytes written.
 * Returns HALA_OK on success.
 */
HALA_EXPORT hala_status_t hala_graph_serialize(const hala_compute_graph_t* g,
                                                void* buf, int32_t buf_size,
                                                int32_t* out_size);

/**
 * Deserialize a graph from a binary buffer produced by hala_graph_serialize.
 * Returns a newly allocated graph (caller owns). NULL on failure.
 */
HALA_EXPORT hala_compute_graph_t* hala_graph_deserialize(const void* buf,
                                                          int32_t buf_size);

/* ================================================================== */
/*  2. Execution Plan                                                  */
/* ================================================================== */

/**
 * A single step in the execution plan.
 *
 * @field node_id           Corresponding graph node id
 * @field can_inplace       True if this op can execute in-place on its first input
 * @field reuse_buffer_from Node id whose output buffer can be reused (-1 = none)
 */
typedef struct {
    int32_t     node_id;
    bool        can_inplace;
    int32_t     reuse_buffer_from;  /* -1 if no reuse */
} hala_exec_step_t;

/**
 * Execution plan derived from a compute graph.
 *
 * @field steps       Array of execution steps in topological order
 * @field num_steps   Number of steps
 * @field peak_memory Estimated peak memory usage in bytes
 * @field total_flops Estimated total FLOPs
 */
typedef struct {
    hala_exec_step_t*   steps;
    int32_t             num_steps;
    int64_t             peak_memory;
    int64_t             total_flops;
} hala_exec_plan_t;

/** Create an execution plan from a compute graph. Caller owns result. */
HALA_EXPORT hala_exec_plan_t* hala_exec_plan_create(const hala_compute_graph_t* g);

/** Free an execution plan. */
HALA_EXPORT void hala_exec_plan_destroy(hala_exec_plan_t* plan);

/** Print execution plan summary to stdout. */
HALA_EXPORT void hala_exec_plan_print(const hala_exec_plan_t* plan);

/* ================================================================== */
/*  3. Graph Optimization                                              */
/* ================================================================== */

/**
 * Optimization report - statistics from a graph optimization pass.
 *
 * @field nodes_before         Node count before optimization
 * @field nodes_after          Node count after optimization
 * @field constants_folded     Number of constant-folded nodes
 * @field dead_nodes_removed   Number of dead nodes eliminated
 * @field fusion_opportunities Number of fusible operator pairs found
 */
typedef struct {
    int32_t     nodes_before;
    int32_t     nodes_after;
    int32_t     constants_folded;
    int32_t     dead_nodes_removed;
    int32_t     fusion_opportunities;
} hala_optim_report_t;

/**
 * Optimize a compute graph. Returns a new optimized graph (caller owns).
 * The original graph is not modified.
 *
 * Optimization passes:
 *   - Constant folding (all-leaf-input nodes with no grad requirement)
 *   - Dead node elimination (unreachable from outputs)
 *   - Operator fusion marking (matmul+add -> fused_linear, mul+add -> fma)
 *
 * If `report` is non-NULL, it is filled with optimization statistics.
 */
HALA_EXPORT hala_compute_graph_t* hala_graph_optimize(
    const hala_compute_graph_t* g,
    hala_optim_report_t* report);

/* ================================================================== */
/*  4. Schedule Trace (runtime profiling)                              */
/* ================================================================== */

/**
 * A single trace entry recording one executed operation.
 *
 * @field node_id      Graph node id
 * @field op_type      Operation type
 * @field wall_time_us Wall-clock time in microseconds
 * @field memory_bytes Memory consumed by this operation's output
 */
typedef struct {
    int32_t         node_id;
    hala_op_type_t  op_type;
    double          wall_time_us;
    int64_t         memory_bytes;
} hala_trace_entry_t;

/**
 * Schedule trace - collects profiling data for graph execution.
 *
 * @field entries       Array of trace entries
 * @field num_entries   Number of recorded entries
 * @field capacity      Allocated capacity
 * @field total_time_us Sum of all wall_time_us entries
 */
typedef struct {
    hala_trace_entry_t* entries;
    int32_t             num_entries;
    int32_t             capacity;
    double              total_time_us;
} hala_schedule_trace_t;

/** Create an empty trace. Caller owns result. */
HALA_EXPORT hala_schedule_trace_t* hala_trace_create(void);

/** Free a trace and all its entries. */
HALA_EXPORT void hala_trace_destroy(hala_schedule_trace_t* trace);

/** Record one operation into the trace. */
HALA_EXPORT void hala_trace_record(hala_schedule_trace_t* trace,
                                    int32_t node_id,
                                    hala_op_type_t op,
                                    double time_us,
                                    int64_t mem);

/** Print trace summary to stdout. */
HALA_EXPORT void hala_trace_print(const hala_schedule_trace_t* trace);

/** Reset trace (clear all entries, keep allocated memory). */
HALA_EXPORT void hala_trace_reset(hala_schedule_trace_t* trace);

#ifdef __cplusplus
}
#endif
