#ifndef HALA_GIS_SHAPEFILE_H
#define HALA_GIS_SHAPEFILE_H

#include "../gis_types.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hala_shapefile_reader hala_shapefile_reader_t;
typedef struct hala_shapefile_writer hala_shapefile_writer_t;

hala_shapefile_reader_t* hala_shapefile_reader_open(const char* filename);
void hala_shapefile_reader_close(hala_shapefile_reader_t* reader);

size_t hala_shapefile_get_feature_count(hala_shapefile_reader_t* reader);
hala_geometry_t* hala_shapefile_read_geometry(hala_shapefile_reader_t* reader, size_t index);

hala_shapefile_writer_t* hala_shapefile_writer_create(const char* filename, hala_geometry_type_t type);
void hala_shapefile_writer_close(hala_shapefile_writer_t* writer);

int hala_shapefile_write_geometry(hala_shapefile_writer_t* writer, const hala_geometry_t* geom);

#ifdef __cplusplus
}
#endif

#endif
