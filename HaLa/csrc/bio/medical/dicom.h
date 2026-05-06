#ifndef HALA_BIO_DICOM_H
#define HALA_BIO_DICOM_H

#include "../bio_types.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// DICOM标签
typedef struct {
    uint16_t group;
    uint16_t element;
    char* vr;  // Value Representation
    void* value;
    size_t length;
} hala_dicom_tag_t;

// DICOM解析器
typedef struct {
    FILE* file;
    hala_dicom_tag_t* tags;
    size_t n_tags;
    size_t capacity;
} hala_dicom_parser_t;

// 创建DICOM解析器
hala_dicom_parser_t* hala_dicom_parser_create(const char* filename);

// 读取DICOM图像
int hala_dicom_read_image(hala_dicom_parser_t* parser, hala_dicom_image_t* image);

// 写入DICOM文件
int hala_dicom_write(const char* filename, const hala_dicom_image_t* image);

// 读取DICOM标签
int hala_dicom_read_tag(hala_dicom_parser_t* parser, uint16_t group,
                        uint16_t element, void** value, size_t* length);

// 获取患者信息
int hala_dicom_get_patient_info(const hala_dicom_parser_t* parser,
                                 char** patient_id,
                                 char** patient_name,
                                 char** patient_age);

// 获取图像参数
int hala_dicom_get_image_params(const hala_dicom_parser_t* parser,
                                size_t* width, size_t* height,
                                double* pixel_spacing,
                                double* slice_thickness);

// 销毁解析器
void hala_dicom_parser_destroy(hala_dicom_parser_t* parser);

// 销毁DICOM图像
void hala_dicom_image_destroy(hala_dicom_image_t* image);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_DICOM_H
