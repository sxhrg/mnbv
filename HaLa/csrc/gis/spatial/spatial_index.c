#include "spatial_index.h"
#include <stdlib.h>
#include <string.h>

#define MAX_RTREE_ENTRIES 8
#define MIN_RTREE_ENTRIES 4

typedef struct rtree_node {
    hala_bbox_t bbox;
    bool is_leaf;
    size_t count;
    union {
        struct {
            struct rtree_node* children[MAX_RTREE_ENTRIES];
        } internal;
        struct {
            hala_bbox_t bboxes[MAX_RTREE_ENTRIES];
            void* data[MAX_RTREE_ENTRIES];
        } leaf;
    };
} rtree_node_t;

struct hala_spatial_index {
    hala_index_type_t type;
    rtree_node_t* root;
    size_t size;
};

static rtree_node_t* rtree_node_create(bool is_leaf) {
    rtree_node_t* node = (rtree_node_t*)calloc(1, sizeof(rtree_node_t));
    if (!node) return NULL;

    node->is_leaf = is_leaf;
    node->count = 0;
    node->bbox.min_x = INFINITY;
    node->bbox.min_y = INFINITY;
    node->bbox.max_x = -INFINITY;
    node->bbox.max_y = -INFINITY;

    return node;
}

static void bbox_expand(hala_bbox_t* bbox, const hala_bbox_t* other) {
    if (other->min_x < bbox->min_x) bbox->min_x = other->min_x;
    if (other->min_y < bbox->min_y) bbox->min_y = other->min_y;
    if (other->max_x > bbox->max_x) bbox->max_x = other->max_x;
    if (other->max_y > bbox->max_y) bbox->max_y = other->max_y;
}

static bool bbox_intersects(const hala_bbox_t* a, const hala_bbox_t* b) {
    return !(a->max_x < b->min_x || a->min_x > b->max_x ||
             a->max_y < b->min_y || a->min_y > b->max_y);
}

static double bbox_area(const hala_bbox_t* bbox) {
    return (bbox->max_x - bbox->min_x) * (bbox->max_y - bbox->min_y);
}

static void rtree_node_destroy(rtree_node_t* node) {
    if (!node) return;

    if (!node->is_leaf) {
        for (size_t i = 0; i < node->count; i++) {
            rtree_node_destroy(node->internal.children[i]);
        }
    }

    free(node);
}

hala_spatial_index_t* hala_spatial_index_create(hala_index_type_t type) {
    hala_spatial_index_t* index = (hala_spatial_index_t*)malloc(sizeof(hala_spatial_index_t));
    if (!index) return NULL;

    index->type = type;
    index->root = rtree_node_create(true);
    index->size = 0;

    if (!index->root) {
        free(index);
        return NULL;
    }

    return index;
}

void hala_spatial_index_destroy(hala_spatial_index_t* index) {
    if (!index) return;

    rtree_node_destroy(index->root);
    free(index);
}

static int rtree_insert_leaf(rtree_node_t* node, const hala_bbox_t* bbox, void* data) {
    if (node->count >= MAX_RTREE_ENTRIES) {
        return -1;
    }

    node->leaf.bboxes[node->count] = *bbox;
    node->leaf.data[node->count] = data;
    node->count++;

    bbox_expand(&node->bbox, bbox);

    return 0;
}

int hala_spatial_index_insert(hala_spatial_index_t* index,
                               const hala_bbox_t* bbox,
                               void* data) {
    if (!index || !bbox) return -1;

    if (index->root->is_leaf) {
        int result = rtree_insert_leaf(index->root, bbox, data);
        if (result == 0) {
            index->size++;
        }
        return result;
    }

    return -1;
}

int hala_spatial_index_remove(hala_spatial_index_t* index,
                               const hala_bbox_t* bbox,
                               void* data) {
    return -1;
}

static void rtree_query_recursive(rtree_node_t* node,
                                   const hala_bbox_t* bbox,
                                   hala_spatial_query_callback_t callback,
                                   void* user_data) {
    if (!node || !bbox_intersects(&node->bbox, bbox)) {
        return;
    }

    if (node->is_leaf) {
        for (size_t i = 0; i < node->count; i++) {
            if (bbox_intersects(&node->leaf.bboxes[i], bbox)) {
                callback(node->leaf.data[i], user_data);
            }
        }
    } else {
        for (size_t i = 0; i < node->count; i++) {
            rtree_query_recursive(node->internal.children[i], bbox, callback, user_data);
        }
    }
}

int hala_spatial_index_query(hala_spatial_index_t* index,
                              const hala_bbox_t* bbox,
                              hala_spatial_query_callback_t callback,
                              void* user_data) {
    if (!index || !bbox || !callback) return -1;

    rtree_query_recursive(index->root, bbox, callback, user_data);

    return 0;
}

int hala_spatial_index_nearest(hala_spatial_index_t* index,
                                double x, double y,
                                size_t k,
                                hala_spatial_query_callback_t callback,
                                void* user_data) {
    return -1;
}

size_t hala_spatial_index_size(const hala_spatial_index_t* index) {
    return index ? index->size : 0;
}
