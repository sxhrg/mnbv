#include "geojson.h"
#include <stdlib.h>
#include <string.h>

struct hala_geojson_reader {
    FILE* file;
    char* buffer;
    size_t buffer_size;
};

struct hala_geojson_writer {
    FILE* file;
    bool first_feature;
};

hala_geojson_reader_t* hala_geojson_reader_open(const char* filename) {
    if (!filename) return NULL;

    hala_geojson_reader_t* reader = (hala_geojson_reader_t*)malloc(sizeof(hala_geojson_reader_t));
    if (!reader) return NULL;

    reader->file = fopen(filename, "r");
    if (!reader->file) {
        free(reader);
        return NULL;
    }

    reader->buffer_size = 4096;
    reader->buffer = (char*)malloc(reader->buffer_size);
    if (!reader->buffer) {
        fclose(reader->file);
        free(reader);
        return NULL;
    }

    return reader;
}

void hala_geojson_reader_close(hala_geojson_reader_t* reader) {
    if (!reader) return;

    if (reader->file) fclose(reader->file);
    free(reader->buffer);
    free(reader);
}

hala_geometry_t* hala_geojson_read_geometry(hala_geojson_reader_t* reader) {
    return NULL;
}

int hala_geojson_read_feature(hala_geojson_reader_t* reader,
                               hala_geometry_t** geom,
                               char*** properties_keys,
                               char*** properties_values,
                               size_t* num_properties) {
    return -1;
}

hala_geojson_writer_t* hala_geojson_writer_create(const char* filename) {
    if (!filename) return NULL;

    hala_geojson_writer_t* writer = (hala_geojson_writer_t*)malloc(sizeof(hala_geojson_writer_t));
    if (!writer) return NULL;

    writer->file = fopen(filename, "w");
    if (!writer->file) {
        free(writer);
        return NULL;
    }

    writer->first_feature = true;
    fprintf(writer->file, "{\"type\":\"FeatureCollection\",\"features\":[\n");

    return writer;
}

void hala_geojson_writer_close(hala_geojson_writer_t* writer) {
    if (!writer) return;

    if (writer->file) {
        fprintf(writer->file, "\n]}\n");
        fclose(writer->file);
    }
    free(writer);
}

int hala_geojson_write_geometry(hala_geojson_writer_t* writer, const hala_geometry_t* geom) {
    if (!writer || !geom) return -1;

    return 0;
}

int hala_geojson_write_feature(hala_geojson_writer_t* writer,
                                const hala_geometry_t* geom,
                                const char** properties_keys,
                                const char** properties_values,
                                size_t num_properties) {
    if (!writer || !geom) return -1;

    if (!writer->first_feature) {
        fprintf(writer->file, ",\n");
    }
    writer->first_feature = false;

    fprintf(writer->file, "{\"type\":\"Feature\",\"geometry\":");
    hala_geojson_write_geometry(writer, geom);
    fprintf(writer->file, ",\"properties\":{");

    for (size_t i = 0; i < num_properties; i++) {
        if (i > 0) fprintf(writer->file, ",");
        fprintf(writer->file, "\"%s\":\"%s\"", properties_keys[i], properties_values[i]);
    }

    fprintf(writer->file, "}}");

    return 0;
}
