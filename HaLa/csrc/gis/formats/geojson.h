#ifndef HALA_GIS_GEOJSON_H
#define HALA_GIS_GEOJSON_H

#include "../gis_types.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hala_geojson_reader hala_geojson_reader_t;
typedef struct hala_geojson_writer hala_geojson_writer_t;

hala_geojson_reader_t* hala_geojson_reader_open(const char* filename);
void hala_geojson_reader_close(hala_geojson_reader_t* reader);

hala_geometry_t* hala_geojson_read_geometry(hala_geojson_reader_t* reader);
int hala_geojson_read_feature(hala_geojson_reader_t* reader,
                               hala_geometry_t** geom,
                               char*** properties_keys,
                               char*** properties_values,
                               size_t* num_properties);

hala_geojson_writer_t* hala_geojson_writer_create(const char* filename);
void hala_geojson_writer_close(hala_geojson_writer_t* writer);

int hala_geojson_write_geometry(hala_geojson_writer_t* writer, const hala_geometry_t* geom);
int hala_geojson_write_feature(hala_geojson_writer_t* writer,
                                const hala_geometry_t* geom,
                                const char** properties_keys,
                                const char** properties_values,
                                size_t num_properties);

#ifdef __cplusplus
}
#endif

#endif
