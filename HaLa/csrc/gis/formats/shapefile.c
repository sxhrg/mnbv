#include "shapefile.h"
#include <stdlib.h>
#include <string.h>

struct hala_shapefile_reader {
    FILE* shp_file;
    FILE* shx_file;
    FILE* dbf_file;
    size_t feature_count;
    hala_geometry_type_t geom_type;
};

struct hala_shapefile_writer {
    FILE* shp_file;
    FILE* shx_file;
    FILE* dbf_file;
    hala_geometry_type_t geom_type;
    size_t feature_count;
};

hala_shapefile_reader_t* hala_shapefile_reader_open(const char* filename) {
    if (!filename) return NULL;

    hala_shapefile_reader_t* reader = (hala_shapefile_reader_t*)calloc(1, sizeof(hala_shapefile_reader_t));
    if (!reader) return NULL;

    char shp_path[512];
    snprintf(shp_path, sizeof(shp_path), "%s.shp", filename);
    reader->shp_file = fopen(shp_path, "rb");

    if (!reader->shp_file) {
        free(reader);
        return NULL;
    }

    return reader;
}

void hala_shapefile_reader_close(hala_shapefile_reader_t* reader) {
    if (!reader) return;

    if (reader->shp_file) fclose(reader->shp_file);
    if (reader->shx_file) fclose(reader->shx_file);
    if (reader->dbf_file) fclose(reader->dbf_file);
    free(reader);
}

size_t hala_shapefile_get_feature_count(hala_shapefile_reader_t* reader) {
    return reader ? reader->feature_count : 0;
}

hala_geometry_t* hala_shapefile_read_geometry(hala_shapefile_reader_t* reader, size_t index) {
    return NULL;
}

hala_shapefile_writer_t* hala_shapefile_writer_create(const char* filename, hala_geometry_type_t type) {
    if (!filename) return NULL;

    hala_shapefile_writer_t* writer = (hala_shapefile_writer_t*)calloc(1, sizeof(hala_shapefile_writer_t));
    if (!writer) return NULL;

    char shp_path[512];
    snprintf(shp_path, sizeof(shp_path), "%s.shp", filename);
    writer->shp_file = fopen(shp_path, "wb");

    if (!writer->shp_file) {
        free(writer);
        return NULL;
    }

    writer->geom_type = type;
    writer->feature_count = 0;

    return writer;
}

void hala_shapefile_writer_close(hala_shapefile_writer_t* writer) {
    if (!writer) return;

    if (writer->shp_file) fclose(writer->shp_file);
    if (writer->shx_file) fclose(writer->shx_file);
    if (writer->dbf_file) fclose(writer->dbf_file);
    free(writer);
}

int hala_shapefile_write_geometry(hala_shapefile_writer_t* writer, const hala_geometry_t* geom) {
    if (!writer || !geom) return -1;

    writer->feature_count++;
    return 0;
}
