#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif

#include "hala_parallel.h"
#include "hala_memory.h"
#include "hala_test.h"

#include <string.h>

static const hala_sched_topology_entry_t* hala_sched_find_entry(
    const hala_sched_topology_entry_t* entries,
    size_t entry_count,
    uint64_t task_id)
{
    size_t index;

    if (entries == NULL) {
        return NULL;
    }
    for (index = 0u; index < entry_count; ++index) {
        if (entries[index].task_id == task_id) {
            return &entries[index];
        }
    }
    return NULL;
}

static size_t hala_sched_count_trace_events(
    const hala_sched_trace_buffer_t* trace,
    hala_sched_trace_event_t event)
{
    size_t index;
    size_t count = 0u;

    if (trace == NULL) {
        return 0u;
    }
    for (index = 0u; index < trace->record_count; ++index) {
        if (trace->records[index].event == event) {
            count += 1u;
        }
    }
    return count;
}

TEST(desktop_research_sample_builds_expected_topology_and_template) {
    hala_sched_task_descriptor_t tasks[8];
    hala_sched_dependency_t dependencies[8];
    hala_sched_topology_entry_t entries[8];
    hala_sched_graph_spec_t graph;
    hala_sched_graph_snapshot_t snapshot;
    hala_sched_thread_pool_template_t pool_template;
    size_t entry_count = 0u;

    ASSERT_EQ(
        hala_sched_graph_spec_init(
            &graph,
            tasks,
            8u,
            dependencies,
            8u,
            999u,
            "placeholder"),
        HALA_OK);
    ASSERT_EQ(
        hala_sched_graph_load_acceptance_sample(&graph, "desktop_research_batch"),
        HALA_OK);
    ASSERT_EQ(graph.graph_id, 2001u);
    ASSERT_EQ(graph.task_count, 4u);
    ASSERT_EQ(graph.dependency_count, 3u);
    ASSERT_TRUE(strcmp(graph.graph_name, "desktop_research_batch") == 0);

    ASSERT_EQ(
        hala_sched_graph_topology_build(&graph, entries, 8u, &entry_count, &snapshot),
        HALA_OK);
    ASSERT_EQ(entry_count, 4u);
    ASSERT_EQ(snapshot.task_count, 4u);
    ASSERT_EQ(snapshot.dependency_count, 3u);
    ASSERT_EQ(snapshot.cpu_task_count, 1u);
    ASSERT_EQ(snapshot.gpu_task_count, 1u);
    ASSERT_EQ(snapshot.io_task_count, 1u);
    ASSERT_EQ(snapshot.background_task_count, 1u);
    ASSERT_EQ(snapshot.max_layer_width, 1u);
    ASSERT_EQ(snapshot.max_dependency_depth, 3u);
    ASSERT_TRUE((snapshot.diagnostic_flags & HALA_SCHED_DIAG_MIXED_EXECUTION) != 0u);
    ASSERT_TRUE((snapshot.diagnostic_flags & HALA_SCHED_DIAG_HAS_GPU_BRIDGE) != 0u);
    ASSERT_TRUE((snapshot.diagnostic_flags & HALA_SCHED_DIAG_HAS_CROSS_DEVICE) != 0u);
    ASSERT_TRUE((snapshot.diagnostic_flags & HALA_SCHED_DIAG_HAS_DEGRADE) != 0u);
    ASSERT_NEAR(snapshot.total_estimated_cost_us, 26400.0, 1e-9);
    ASSERT_NEAR(snapshot.critical_path_cost_us, 26400.0, 1e-9);
    ASSERT_TRUE(strcmp(snapshot.object_type, "hala.task_graph_snapshot") == 0);
    ASSERT_TRUE(strcmp(snapshot.trace_object_type, "hala.schedule_log") == 0);

    ASSERT_EQ_I64(entries[0].task_id, 1u);
    ASSERT_EQ_I64(entries[1].task_id, 2u);
    ASSERT_EQ_I64(entries[2].task_id, 3u);
    ASSERT_EQ_I64(entries[3].task_id, 4u);
    ASSERT_EQ(entries[1].suggested_lane, 0);
    ASSERT_EQ(entries[1].steal_domain, 0);
    ASSERT_EQ(entries[2].suggested_lane, 0);
    ASSERT_EQ(entries[2].executor, HALA_SCHED_EXECUTOR_GPU_QUEUE);
    ASSERT_EQ(entries[3].executor, HALA_SCHED_EXECUTOR_BACKGROUND);

    ASSERT_EQ(
        hala_sched_thread_pool_template_from_workflow(
            &pool_template,
            "desktop_research_batch"),
        HALA_OK);
    ASSERT_EQ(pool_template.target_threads, 12u);
    ASSERT_EQ(pool_template.max_threads, 24u);
    ASSERT_EQ(pool_template.reserved_gpu_submitters, 2u);
    ASSERT_EQ(pool_template.numa_policy, HALA_SCHED_NUMA_PREFER_LOCAL);
    ASSERT_TRUE(
        strcmp(
            pool_template.degradation_policy,
            "prefer_cpu_batch_fallback_then_reduce_lane_width") == 0);
    PASS();
}

TEST(gpu_submission_runtime_artifacts_and_acceptance_profile_are_stable) {
    hala_sched_task_descriptor_t tasks[8];
    hala_sched_dependency_t dependencies[8];
    hala_sched_topology_entry_t entries[8];
    hala_sched_graph_spec_t graph;
    hala_sched_device_capability_t devices[4];
    hala_sched_device_catalog_t catalog;
    hala_sched_gpu_job_ticket_t ticket;
    hala_sched_trace_record_t records[24];
    hala_sched_trace_buffer_t trace;
    hala_sched_acceptance_profile_t profile;
    const hala_sched_topology_entry_t* gpu_entry;
    size_t entry_count = 0u;

    ASSERT_EQ(
        hala_sched_graph_spec_init(
            &graph,
            tasks,
            8u,
            dependencies,
            8u,
            999u,
            "placeholder"),
        HALA_OK);
    ASSERT_EQ(
        hala_sched_graph_load_acceptance_sample(&graph, "gpu_submission_recovery"),
        HALA_OK);
    ASSERT_EQ(
        hala_sched_graph_topology_build(&graph, entries, 8u, &entry_count, NULL),
        HALA_OK);
    ASSERT_EQ(entry_count, 3u);

    gpu_entry = hala_sched_find_entry(entries, entry_count, 21u);
    ASSERT_NOT_NULL(gpu_entry);
    ASSERT_EQ(gpu_entry->kind, HALA_SCHED_TASK_KIND_GPU);
    ASSERT_EQ(gpu_entry->suggested_lane, 0);
    ASSERT_EQ(gpu_entry->steal_domain, -1);

    ASSERT_EQ(
        hala_sched_device_catalog_init(&catalog, devices, 4u, "foundation_freeze"),
        HALA_OK);
    ASSERT_EQ(hala_sched_device_catalog_seed_foundation(&catalog), HALA_OK);
    ASSERT_EQ(catalog.device_count, 4u);
    ASSERT_EQ_I64(catalog.catalog_revision, 6u);
    ASSERT_EQ(hala_sched_device_catalog_find(&catalog, 2u), 1);
    ASSERT_TRUE(strcmp(catalog.devices[1].backend_name, "hala-gpu") == 0);
    ASSERT_TRUE(
        strcmp(
            catalog.devices[1].diagnostic_record,
            "submission queue available") == 0);

    ASSERT_EQ(
        hala_sched_gpu_job_ticket_from_topology_entry(
            &graph,
            gpu_entry,
            0u,
            0u,
            0u,
            &ticket),
        HALA_OK);
    ASSERT_EQ_I64(ticket.ticket_id, 2003021u);
    ASSERT_EQ_I64(ticket.correlation_id, 2103021u);
    ASSERT_EQ(ticket.submission_ordinal, 1u);
    ASSERT_EQ(ticket.retry_budget, 1u);
    ASSERT_EQ(ticket.state, HALA_SCHED_TASK_STATE_READY);
    ASSERT_EQ_I64(ticket.input_bytes, 8388608u);
    ASSERT_EQ_I64(ticket.output_bytes, 8388608u);
    ASSERT_EQ_I64(ticket.scratch_bytes, 1048576u);
    ASSERT_TRUE(strcmp(ticket.queue_name, "gpu-main-0") == 0);
    ASSERT_TRUE(strcmp(ticket.kernel_name, "drain_gpu_queue") == 0);

    ASSERT_EQ(
        hala_sched_trace_buffer_init(
            &trace,
            records,
            sizeof(records) / sizeof(records[0]),
            graph.graph_id,
            "gpu_submission_recovery"),
        HALA_OK);
    ASSERT_EQ(hala_sched_trace_capture_topology(&graph, &trace), HALA_OK);
    ASSERT_EQ(trace.record_count, 18u);
    ASSERT_EQ(trace.records[0].event, HALA_SCHED_TRACE_SUBMITTED);
    ASSERT_EQ_I64(trace.records[0].task_id, 21u);
    ASSERT_EQ(hala_sched_count_trace_events(&trace, HALA_SCHED_TRACE_GPU_ENQUEUED), 1u);
    ASSERT_EQ(hala_sched_count_trace_events(&trace, HALA_SCHED_TRACE_STEAL_SUCCESS), 1u);
    ASSERT_EQ(hala_sched_count_trace_events(&trace, HALA_SCHED_TRACE_COMPLETED), 3u);
    ASSERT_TRUE(trace.records[3].related_ticket_id == ticket.ticket_id);

    hala_sched_acceptance_profile_foundation(&profile);
    ASSERT_EQ(profile.gate_count, HALA_SCHED_ACCEPTANCE_GATE_COUNT);
    ASSERT_TRUE(strcmp(profile.stage_name, "foundation_freeze") == 0);
    ASSERT_TRUE(strcmp(profile.gates[0].label, "dag_replay_match_rate") == 0);
    ASSERT_EQ(
        hala_sched_acceptance_profile_record(
            &profile,
            HALA_SCHED_BENCHMARK_CORRECTNESS,
            1.0),
        HALA_OK);
    ASSERT_EQ(
        hala_sched_acceptance_profile_record(
            &profile,
            HALA_SCHED_BENCHMARK_PERFORMANCE_CEILING,
            0.90),
        HALA_OK);
    ASSERT_EQ(
        hala_sched_acceptance_profile_record(
            &profile,
            HALA_SCHED_BENCHMARK_DEGRADATION_STABILITY,
            0.995),
        HALA_OK);
    ASSERT_TRUE(hala_sched_acceptance_profile_passes(&profile));
    ASSERT_EQ(
        hala_sched_acceptance_profile_record(
            &profile,
            HALA_SCHED_BENCHMARK_CORRECTNESS,
            0.98),
        HALA_OK);
    ASSERT_FALSE(hala_sched_acceptance_profile_passes(&profile));
    PASS();
}

TEST(task_scheduler_runtime_flows_through_shared_memory_stats) {
    hala_sched_task_descriptor_t tasks[8];
    hala_sched_dependency_t dependencies[8];
    hala_sched_graph_spec_t graph;
    hala_sched_trace_record_t records[24];
    hala_sched_trace_buffer_t trace;
    hala_mem_stats_t before;
    hala_mem_stats_t after_topology;
    hala_mem_stats_t after_trace;
    size_t entry_count = 0u;
    hala_sched_topology_entry_t entries[8];

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_sched_graph_spec_init(
            &graph,
            tasks,
            8u,
            dependencies,
            8u,
            999u,
            "placeholder"),
        HALA_OK);
    ASSERT_EQ(
        hala_sched_graph_load_acceptance_sample(&graph, "gpu_submission_recovery"),
        HALA_OK);
    ASSERT_EQ(
        hala_sched_graph_topology_build(&graph, entries, 8u, &entry_count, NULL),
        HALA_OK);
    ASSERT_EQ(entry_count, 3u);

    after_topology = hala_mem_get_stats();
    ASSERT_EQ_I64(after_topology.bytes_allocated, 0);
    ASSERT_TRUE(after_topology.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_topology.free_count > before.free_count);
    ASSERT_TRUE(after_topology.peak_bytes > 0);

    ASSERT_EQ(
        hala_sched_trace_buffer_init(
            &trace,
            records,
            sizeof(records) / sizeof(records[0]),
            graph.graph_id,
            "gpu_submission_recovery"),
        HALA_OK);
    ASSERT_EQ(hala_sched_trace_capture_topology(&graph, &trace), HALA_OK);
    ASSERT_EQ(trace.record_count, 18u);

    after_trace = hala_mem_get_stats();
    ASSERT_EQ_I64(after_trace.bytes_allocated, 0);
    ASSERT_TRUE(after_trace.alloc_count > after_topology.alloc_count);
    ASSERT_TRUE(after_trace.free_count > after_topology.free_count);
    ASSERT_TRUE(after_trace.peak_bytes >= after_trace.bytes_allocated);
    PASS();
}

TEST(task_scheduler_workflow_formatters_flow_through_shared_memory_stats) {
    char runtime_buffer[131072];
    char bundle_buffer[131072];
    int32_t written = 0;
    hala_mem_stats_t before;
    hala_mem_stats_t after_runtime;
    hala_mem_stats_t after_bundle;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_sched_workflow_runtime_format(
            "desktop_research_batch",
            runtime_buffer,
            (int32_t)sizeof(runtime_buffer),
            &written),
        HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_TRUE(strstr(runtime_buffer, "workflow_id=desktop_research_batch") != NULL);

    after_runtime = hala_mem_get_stats();
    ASSERT_EQ_I64(after_runtime.bytes_allocated, 0);
    ASSERT_TRUE(after_runtime.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_runtime.free_count > before.free_count);
    ASSERT_TRUE(after_runtime.peak_bytes > 0);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_sched_workflow_bundle_format(
            "desktop_research_batch",
            bundle_buffer,
            (int32_t)sizeof(bundle_buffer),
            &written),
        HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_TRUE(strstr(bundle_buffer, "workflow_id=desktop_research_batch") != NULL);

    after_bundle = hala_mem_get_stats();
    ASSERT_EQ_I64(after_bundle.bytes_allocated, 0);
    ASSERT_TRUE(after_bundle.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_bundle.free_count > before.free_count);
    ASSERT_TRUE(after_bundle.peak_bytes > 0);
    PASS();
}

TEST(task_scheduler_workflow_bundle_exposes_operator_promotion_formal_object) {
    char bundle_buffer[131072];
    int32_t written = 0;

    ASSERT_EQ(
        hala_sched_workflow_bundle_format(
            "desktop_research_batch",
            bundle_buffer,
            (int32_t)sizeof(bundle_buffer),
            &written),
        HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_TRUE(
        strstr(bundle_buffer, ".object_name=operator_promotion_list") != NULL);
    ASSERT_TRUE(
        strstr(
            bundle_buffer,
            ".asset_path=assets/operator_promotion_list.json") != NULL);
    ASSERT_TRUE(
        strstr(
            bundle_buffer,
            "foundation_integrity_report.required_static_objects=operator_promotion_list") != NULL);
    ASSERT_TRUE(
        strstr(
            bundle_buffer,
            "first_usable_readiness_report.status=ready") != NULL);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("Task Scheduler");

    RUN_TEST(desktop_research_sample_builds_expected_topology_and_template);
    RUN_TEST(gpu_submission_runtime_artifacts_and_acceptance_profile_are_stable);
    RUN_TEST(task_scheduler_runtime_flows_through_shared_memory_stats);
    RUN_TEST(task_scheduler_workflow_formatters_flow_through_shared_memory_stats);
    RUN_TEST(task_scheduler_workflow_bundle_exposes_operator_promotion_formal_object);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
