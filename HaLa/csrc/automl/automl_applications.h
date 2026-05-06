#ifndef HALA_AUTOML_APPLICATIONS_H
#define HALA_AUTOML_APPLICATIONS_H

#include "automl_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Tabular Data AutoML
// ============================================================================

// Tabular AutoML configuration
typedef struct {
    hala_task_type_t task_type;
    int auto_detect_types;           // Automatically detect feature types
    int handle_missing;              // Handle missing values
    int handle_outliers;             // Handle outliers
    int handle_imbalance;            // Handle class imbalance
    int enable_feature_engineering;
    int enable_feature_selection;
    int enable_ensemble;
    size_t max_time_seconds;
    size_t max_models;
    const char* metric;
} hala_tabular_automl_config_t;

// Create tabular AutoML
typedef struct hala_tabular_automl hala_tabular_automl_t;

hala_tabular_automl_t* hala_tabular_automl_create(
    const hala_tabular_automl_config_t* config
);

// Fit on tabular data
int hala_tabular_automl_fit(
    hala_tabular_automl_t* automl,
    const hala_dataset_t* train_data,
    const hala_dataset_t* val_data
);

// Predict
int hala_tabular_automl_predict(
    const hala_tabular_automl_t* automl,
    const double** X,
    size_t n_samples,
    double* predictions
);

// Predict probabilities (for classification)
int hala_tabular_automl_predict_proba(
    const hala_tabular_automl_t* automl,
    const double** X,
    size_t n_samples,
    double** probabilities
);

// Get feature importance
int hala_tabular_automl_feature_importance(
    const hala_tabular_automl_t* automl,
    double** importances,
    char*** feature_names
);

// Get leaderboard
int hala_tabular_automl_leaderboard(
    const hala_tabular_automl_t* automl,
    hala_model_metrics_t** metrics,
    size_t* n_models
);

// Export best model
int hala_tabular_automl_export(
    const hala_tabular_automl_t* automl,
    const char* filename,
    const char* format               // "pickle", "onnx", "pmml"
);

void hala_tabular_automl_destroy(hala_tabular_automl_t* automl);

// ============================================================================
// Time Series AutoML
// ============================================================================

// Time series task types
typedef enum {
    HALA_TS_FORECASTING,
    HALA_TS_CLASSIFICATION,
    HALA_TS_ANOMALY_DETECTION,
    HALA_TS_SEGMENTATION
} hala_timeseries_task_t;

// Time series features
typedef struct {
    double* values;
    uint64_t* timestamps;
    size_t length;
    double frequency;                // Sampling frequency
    int has_seasonality;
    int seasonality_period;
    int has_trend;
} hala_timeseries_t;

// Time series AutoML configuration
typedef struct {
    hala_timeseries_task_t task_type;
    size_t forecast_horizon;         // Steps to forecast
    size_t lookback_window;          // Historical window size
    int auto_detect_seasonality;
    int auto_detect_trend;
    int enable_exogenous;            // Use exogenous variables
    int enable_ensemble;
    size_t max_time_seconds;
    const char* metric;
} hala_timeseries_automl_config_t;

// Time series models
typedef enum {
    HALA_TS_MODEL_ARIMA,
    HALA_TS_MODEL_SARIMA,
    HALA_TS_MODEL_ETS,
    HALA_TS_MODEL_PROPHET,
    HALA_TS_MODEL_LSTM,
    HALA_TS_MODEL_GRU,
    HALA_TS_MODEL_TRANSFORMER,
    HALA_TS_MODEL_NBEATS,
    HALA_TS_MODEL_DEEPAR
} hala_timeseries_model_t;

// Create time series AutoML
typedef struct hala_timeseries_automl hala_timeseries_automl_t;

hala_timeseries_automl_t* hala_timeseries_automl_create(
    const hala_timeseries_automl_config_t* config
);

// Fit on time series data
int hala_timeseries_automl_fit(
    hala_timeseries_automl_t* automl,
    const hala_timeseries_t* train_data,
    const hala_timeseries_t* val_data
);

// Forecast future values
int hala_timeseries_automl_forecast(
    const hala_timeseries_automl_t* automl,
    size_t n_steps,
    double* forecasts,
    double* confidence_lower,
    double* confidence_upper
);

// Detect anomalies
int hala_timeseries_automl_detect_anomalies(
    const hala_timeseries_automl_t* automl,
    const hala_timeseries_t* data,
    int** anomaly_indices,
    double** anomaly_scores,
    size_t* n_anomalies
);

// Get model components (trend, seasonality, residuals)
int hala_timeseries_automl_decompose(
    const hala_timeseries_automl_t* automl,
    const hala_timeseries_t* data,
    double** trend,
    double** seasonal,
    double** residual
);

void hala_timeseries_automl_destroy(hala_timeseries_automl_t* automl);

// ============================================================================
// Text AutoML
// ============================================================================

// Text task types
typedef enum {
    HALA_TEXT_CLASSIFICATION,
    HALA_TEXT_SENTIMENT_ANALYSIS,
    HALA_TEXT_NER,                   // Named Entity Recognition
    HALA_TEXT_TOPIC_MODELING,
    HALA_TEXT_SUMMARIZATION,
    HALA_TEXT_QUESTION_ANSWERING
} hala_text_task_t;

// Text preprocessing options
typedef struct {
    int lowercase;
    int remove_punctuation;
    int remove_stopwords;
    int stemming;
    int lemmatization;
    int remove_numbers;
    int remove_urls;
    int remove_html;
} hala_text_preprocess_config_t;

// Text vectorization methods
typedef enum {
    HALA_TEXT_VEC_BOW,               // Bag of Words
    HALA_TEXT_VEC_TFIDF,             // TF-IDF
    HALA_TEXT_VEC_WORD2VEC,
    HALA_TEXT_VEC_GLOVE,
    HALA_TEXT_VEC_FASTTEXT,
    HALA_TEXT_VEC_BERT,
    HALA_TEXT_VEC_TRANSFORMER
} hala_text_vectorization_t;

// Text AutoML configuration
typedef struct {
    hala_text_task_t task_type;
    hala_text_preprocess_config_t preprocess;
    hala_text_vectorization_t vectorization;
    size_t max_vocab_size;
    size_t max_sequence_length;
    int use_pretrained_embeddings;
    const char* pretrained_model;    // e.g., "bert-base-uncased"
    int enable_ensemble;
    size_t max_time_seconds;
    const char* metric;
} hala_text_automl_config_t;

// Text dataset
typedef struct {
    char** texts;
    double* labels;
    size_t n_samples;
    char** label_names;
    size_t n_classes;
} hala_text_dataset_t;

// Create text AutoML
typedef struct hala_text_automl hala_text_automl_t;

hala_text_automl_t* hala_text_automl_create(
    const hala_text_automl_config_t* config
);

// Fit on text data
int hala_text_automl_fit(
    hala_text_automl_t* automl,
    const hala_text_dataset_t* train_data,
    const hala_text_dataset_t* val_data
);

// Predict
int hala_text_automl_predict(
    const hala_text_automl_t* automl,
    const char** texts,
    size_t n_samples,
    double* predictions
);

// Predict with probabilities
int hala_text_automl_predict_proba(
    const hala_text_automl_t* automl,
    const char** texts,
    size_t n_samples,
    double** probabilities
);

// Extract features from text
int hala_text_automl_extract_features(
    const hala_text_automl_t* automl,
    const char** texts,
    size_t n_samples,
    double*** features,
    size_t* n_features
);

// Get important words/phrases
int hala_text_automl_feature_importance(
    const hala_text_automl_t* automl,
    char*** important_words,
    double** importance_scores,
    size_t* n_words
);

void hala_text_automl_destroy(hala_text_automl_t* automl);

// ============================================================================
// Image AutoML
// ============================================================================

// Image task types
typedef enum {
    HALA_IMAGE_CLASSIFICATION,
    HALA_IMAGE_OBJECT_DETECTION,
    HALA_IMAGE_SEGMENTATION,
    HALA_IMAGE_FACE_RECOGNITION,
    HALA_IMAGE_ANOMALY_DETECTION
} hala_image_task_t;

// Image augmentation options
typedef struct {
    int random_flip;
    int random_rotation;
    double rotation_range;
    int random_zoom;
    double zoom_range;
    int random_crop;
    int color_jitter;
    int random_brightness;
    int random_contrast;
    int gaussian_noise;
} hala_image_augmentation_config_t;

// Image AutoML configuration
typedef struct {
    hala_image_task_t task_type;
    size_t image_height;
    size_t image_width;
    size_t n_channels;
    hala_image_augmentation_config_t augmentation;
    const char* pretrained_backbone;  // e.g., "resnet50", "efficientnet"
    int use_transfer_learning;
    int enable_ensemble;
    size_t max_time_seconds;
    size_t batch_size;
    const char* metric;
} hala_image_automl_config_t;

// Image dataset
typedef struct {
    unsigned char*** images;         // [n_samples][height][width][channels]
    double* labels;
    size_t n_samples;
    size_t height;
    size_t width;
    size_t n_channels;
    char** label_names;
    size_t n_classes;
} hala_image_dataset_t;

// Create image AutoML
typedef struct hala_image_automl hala_image_automl_t;

hala_image_automl_t* hala_image_automl_create(
    const hala_image_automl_config_t* config
);

// Fit on image data
int hala_image_automl_fit(
    hala_image_automl_t* automl,
    const hala_image_dataset_t* train_data,
    const hala_image_dataset_t* val_data
);

// Predict
int hala_image_automl_predict(
    const hala_image_automl_t* automl,
    const unsigned char*** images,
    size_t n_samples,
    double* predictions
);

// Predict with probabilities
int hala_image_automl_predict_proba(
    const hala_image_automl_t* automl,
    const unsigned char*** images,
    size_t n_samples,
    double** probabilities
);

// Object detection
typedef struct {
    double x, y, width, height;
    double confidence;
    int class_id;
} hala_bounding_box_t;

int hala_image_automl_detect_objects(
    const hala_image_automl_t* automl,
    const unsigned char** image,
    hala_bounding_box_t** boxes,
    size_t* n_boxes
);

// Semantic segmentation
int hala_image_automl_segment(
    const hala_image_automl_t* automl,
    const unsigned char** image,
    int** segmentation_mask
);

// Extract features
int hala_image_automl_extract_features(
    const hala_image_automl_t* automl,
    const unsigned char*** images,
    size_t n_samples,
    double*** features,
    size_t* n_features
);

void hala_image_automl_destroy(hala_image_automl_t* automl);

// ============================================================================
// Multi-Modal AutoML
// ============================================================================

// Multi-modal data types
typedef enum {
    HALA_MODAL_TABULAR,
    HALA_MODAL_TEXT,
    HALA_MODAL_IMAGE,
    HALA_MODAL_AUDIO,
    HALA_MODAL_VIDEO
} hala_modal_type_t;

// Multi-modal dataset
typedef struct {
    void** modalities;               // Array of different modality data
    hala_modal_type_t* modal_types;
    size_t n_modalities;
    double* labels;
    size_t n_samples;
} hala_multimodal_dataset_t;

// Multi-modal AutoML configuration
typedef struct {
    hala_task_type_t task_type;
    hala_modal_type_t* modal_types;
    size_t n_modalities;
    const char* fusion_strategy;     // "early", "late", "hybrid"
    int enable_cross_modal_attention;
    int enable_ensemble;
    size_t max_time_seconds;
    const char* metric;
} hala_multimodal_automl_config_t;

// Create multi-modal AutoML
typedef struct hala_multimodal_automl hala_multimodal_automl_t;

hala_multimodal_automl_t* hala_multimodal_automl_create(
    const hala_multimodal_automl_config_t* config
);

// Fit on multi-modal data
int hala_multimodal_automl_fit(
    hala_multimodal_automl_t* automl,
    const hala_multimodal_dataset_t* train_data,
    const hala_multimodal_dataset_t* val_data
);

// Predict
int hala_multimodal_automl_predict(
    const hala_multimodal_automl_t* automl,
    const hala_multimodal_dataset_t* data,
    double* predictions
);

void hala_multimodal_automl_destroy(hala_multimodal_automl_t* automl);

// ============================================================================
// AutoML Utilities
// ============================================================================

// Automatic task detection
hala_task_type_t hala_detect_task_type(const hala_dataset_t* dataset);

// Automatic metric selection
const char* hala_select_metric(hala_task_type_t task_type);

// Data quality report
typedef struct {
    size_t n_missing_values;
    size_t n_duplicates;
    size_t n_outliers;
    double imbalance_ratio;
    int has_high_cardinality;
    int has_constant_features;
    char** warnings;
    size_t n_warnings;
} hala_data_quality_report_t;

int hala_generate_data_quality_report(
    const hala_dataset_t* dataset,
    hala_data_quality_report_t* report
);

// Automatic data cleaning
int hala_auto_clean_data(
    const hala_dataset_t* input,
    hala_dataset_t* output,
    char** applied_transformations,
    size_t* n_transformations
);

#ifdef __cplusplus
}
#endif

#endif // HALA_AUTOML_APPLICATIONS_H
