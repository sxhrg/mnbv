#include "dicom.h"
#include <stdlib.h>
#include <string.h>

hala_dicom_parser_t* hala_dicom_parser_create(const char* filename) {
    hala_dicom_parser_t* parser = (hala_dicom_parser_t*)malloc(sizeof(hala_dicom_parser_t));
    if (!parser) return NULL;

    parser->file = fopen(filename, "rb");
    if (!parser->file) {
        free(parser);
        return NULL;
    }

    parser->capacity = 256;
    parser->n_tags = 0;
    parser->tags = (hala_dicom_tag_t*)calloc(parser->capacity, sizeof(hala_dicom_tag_t));

    if (!parser->tags) {
        fclose(parser->file);
        free(parser);
        return NULL;
    }

    return parser;
}

int hala_dicom_read_image(hala_dicom_parser_t* parser, hala_dicom_image_t* image) {
    if (!parser || !image) return HALA_BIO_ERROR_INVALID_INPUT;

    // 简化版DICOM读取
    // 跳过128字节前导码和DICM标识
    fseek(parser->file, 132, SEEK_SET);

    // 读取基本图像参数（占位符实现）
    image->width = 512;
    image->height = 512;
    image->depth = 1;
    image->bits_allocated = 16;
    image->bits_stored = 12;

    // 分配像素数据
    size_t pixel_count = image->width * image->height * image->depth;
    size_t bytes_per_pixel = (image->bits_allocated + 7) / 8;
    image->pixel_data = malloc(pixel_count * bytes_per_pixel);

    if (!image->pixel_data) return HALA_BIO_ERROR_MEMORY;

    // 读取像素数据（简化版）
    // 实际实现需要解析DICOM标签找到像素数据位置
    memset(image->pixel_data, 0, pixel_count * bytes_per_pixel);

    // 初始化元数据
    image->patient_id = strdup("UNKNOWN");
    image->study_id = strdup("UNKNOWN");
    image->series_id = strdup("UNKNOWN");

    image->pixel_spacing = (double*)malloc(2 * sizeof(double));
    if (image->pixel_spacing) {
        image->pixel_spacing[0] = 1.0;
        image->pixel_spacing[1] = 1.0;
    }

    image->slice_thickness = 1.0;

    return HALA_BIO_SUCCESS;
}

int hala_dicom_write(const char* filename, const hala_dicom_image_t* image) {
    if (!filename || !image) return HALA_BIO_ERROR_INVALID_INPUT;

    FILE* file = fopen(filename, "wb");
    if (!file) return HALA_BIO_ERROR_IO;

    // 写入DICOM前导码
    uint8_t preamble[128] = {0};
    fwrite(preamble, 1, 128, file);

    // 写入DICM标识
    fwrite("DICM", 1, 4, file);

    // 写入图像数据（简化版）
    size_t pixel_count = image->width * image->height * image->depth;
    size_t bytes_per_pixel = (image->bits_allocated + 7) / 8;
    fwrite(image->pixel_data, bytes_per_pixel, pixel_count, file);

    fclose(file);
    return HALA_BIO_SUCCESS;
}

int hala_dicom_read_tag(hala_dicom_parser_t* parser, uint16_t group,
                        uint16_t element, void** value, size_t* length) {
    if (!parser || !value || !length) return HALA_BIO_ERROR_INVALID_INPUT;

    // 查找标签
    for (size_t i = 0; i < parser->n_tags; i++) {
        if (parser->tags[i].group == group && parser->tags[i].element == element) {
            *value = parser->tags[i].value;
            *length = parser->tags[i].length;
            return HALA_BIO_SUCCESS;
        }
    }

    return HALA_BIO_ERROR_INVALID_INPUT;
}

int hala_dicom_get_patient_info(const hala_dicom_parser_t* parser,
                                 char** patient_id,
                                 char** patient_name,
                                 char** patient_age) {
    if (!parser) return HALA_BIO_ERROR_INVALID_INPUT;

    // DICOM标准标签
    // (0010,0020) Patient ID
    // (0010,0010) Patient Name
    // (0010,1010) Patient Age

    if (patient_id) *patient_id = strdup("UNKNOWN");
    if (patient_name) *patient_name = strdup("UNKNOWN");
    if (patient_age) *patient_age = strdup("UNKNOWN");

    return HALA_BIO_SUCCESS;
}

int hala_dicom_get_image_params(const hala_dicom_parser_t* parser,
                                size_t* width, size_t* height,
                                double* pixel_spacing,
                                double* slice_thickness) {
    if (!parser) return HALA_BIO_ERROR_INVALID_INPUT;

    // DICOM标准标签
    // (0028,0010) Rows
    // (0028,0011) Columns
    // (0028,0030) Pixel Spacing
    // (0018,0050) Slice Thickness

    if (width) *width = 512;
    if (height) *height = 512;
    if (pixel_spacing) *pixel_spacing = 1.0;
    if (slice_thickness) *slice_thickness = 1.0;

    return HALA_BIO_SUCCESS;
}

void hala_dicom_parser_destroy(hala_dicom_parser_t* parser) {
    if (!parser) return;

    if (parser->file) fclose(parser->file);

    if (parser->tags) {
        for (size_t i = 0; i < parser->n_tags; i++) {
            free(parser->tags[i].vr);
            free(parser->tags[i].value);
        }
        free(parser->tags);
    }

    free(parser);
}

void hala_dicom_image_destroy(hala_dicom_image_t* image) {
    if (!image) return;

    free(image->pixel_data);
    free(image->patient_id);
    free(image->study_id);
    free(image->series_id);
    free(image->pixel_spacing);
}
