/**
 * 并行图计算配置与支持
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>

/* 全局并行配置 */
static hala_graph_parallel_config_t g_parallel_config = {
    .num_threads = 1,
    .use_gpu = false,
    .gpu_device_id = 0
};

void hala_graph_set_parallel_config(hala_graph_parallel_config_t* config) {
    if (config) {
        g_parallel_config = *config;
    }
}

hala_graph_parallel_config_t* hala_graph_get_parallel_config(void) {
    return &g_parallel_config;
}
