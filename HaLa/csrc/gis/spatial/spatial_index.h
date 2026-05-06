#ifndef HALA_GIS_SPATIAL_INDEX_H
#define HALA_GIS_SPATIAL_INDEX_H

#include "../gis_types.h"

#ifdef __cplusplus
extern "C" {
#endif

hala_spatial_index_t* hala_spatial_index_create(hala_index_type_t type);
void hala_spatial_index_destroy(hala_spatial_index_t* index);

int hala_spatial_index_insert(hala_spatial_index_t* index,
                               const hala_bbox_t* bbox,
                               void* data);

int hala_spatial_index_remove(hala_spatial_index_t* index,
                               const hala_bbox_t* bbox,
                               void* data);

typedef void (*hala_spatial_query_callback_t)(void* data, void* user_data);

int hala_spatial_index_query(hala_spatial_index_t* index,
                              const hala_bbox_t* bbox,
                              hala_spatial_query_callback_t callback,
                              void* user_data);

int hala_spatial_index_nearest(hala_spatial_index_t* index,
                                double x, double y,
                                size_t k,
                                hala_spatial_query_callback_t callback,
                                void* user_data);

size_t hala_spatial_index_size(const hala_spatial_index_t* index);

#ifdef __cplusplus
}
#endif

#endif
