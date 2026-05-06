#ifndef HALA_GIS_GEOTIFF_H
#define HALA_GIS_GEOTIFF_H

#include "../gis_types.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hala_geotiff_reader hala_geotiff_reader_t;
typedef struct hala_geotiff_writer hala_geotiff_writer_t;

typedef struct {
    size_t width;
    size_t height;
    size_t bands;
    int bits_per_sample;
    double geo_transform[6];
    char* projection;
} hala_geotiff_info_t;

hala_geotiff_reader_t* hala_geotiff_reader_open(const char* filename);
void hala_geotiff_reader_close(hala_geotiff_reader_t* reader);

int hala_geotiff_get_info(hala_geotiff_reader_t* reader, hala_geotiff_info_t* info);
int hala_geotiff_read_band(hala_geotiff_reader_t* reader, size_t band, void* buffer);
int hala_geotiff_read_window(hala_geotiff_reader_t* reader,
                              size_t band,
                              size_t x_off, size_t y_off,
                              size_t width, size_t height,
                              void* buffer);

hala_geotiff_writer_t* hala_geotiff_writer_create(const char* filename,
                                                   size_t width,
                                                   size_t height,
                                                   size_t bands,
                                                   int bits_per_sample);
void hala_geotiff_writer_close(hala_geotiff_writer_t* writer);

int hala_geotiff_set_geo_transform(hala_geotiff_writer_t* writer, const double geo_transform[6]);
int hala_geotiff_set_projection(hala_geotiff_writer_t* writer, const char* projection);
int hala_geotiff_write_band(hala_geotiff_writer_t* writer, size_t band, const void* buffer);

#ifdef __cplusplus
}
#endif

#endif
