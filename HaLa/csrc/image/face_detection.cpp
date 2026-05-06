/**
 * face_detection.cpp - Face detection and recognition algorithms
 *
 * Part of HaLa Image/CV/Video subsystem - Deep Learning Vision
 */
#define HALA_BUILDING
#include "hala_image.h"
#include "hala_filter.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ======================================================================
 *  Face Detection Structures
 * ====================================================================== */

typedef struct {
    int32_t x, y, width, height;
    double confidence;
} hala_face_bbox_t;

typedef struct {
    double x, y;
} hala_face_landmark_t;

typedef struct {
    hala_face_bbox_t bbox;
    hala_face_landmark_t landmarks[5]; // left_eye, right_eye, nose, left_mouth, right_mouth
    double* embedding;  // Face embedding vector
    int32_t embedding_dim;
} hala_face_t;

typedef struct {
    int32_t num_faces;
    hala_face_t* faces;
} hala_face_result_t;

/* ======================================================================
 *  Viola-Jones Face Detection (Simplified)
 * ====================================================================== */

typedef struct {
    int32_t num_stages;
    int32_t* num_features_per_stage;
    double** thresholds;
    double* stage_thresholds;
} hala_cascade_classifier_t;

hala_cascade_classifier_t* hala_cascade_classifier_create(int32_t num_stages) {
    hala_cascade_classifier_t* cascade = (hala_cascade_classifier_t*)malloc(
        sizeof(hala_cascade_classifier_t));
    if (!cascade) return NULL;

    cascade->num_stages = num_stages;
    cascade->num_features_per_stage = (int32_t*)calloc(num_stages, sizeof(int32_t));
    cascade->thresholds = (double**)calloc(num_stages, sizeof(double*));
    cascade->stage_thresholds = (double*)calloc(num_stages, sizeof(double));

    if (!cascade->num_features_per_stage || !cascade->thresholds || !cascade->stage_thresholds) {
        if (cascade->num_features_per_stage) free(cascade->num_features_per_stage);
        if (cascade->thresholds) free(cascade->thresholds);
        if (cascade->stage_thresholds) free(cascade->stage_thresholds);
        free(cascade);
        return NULL;
    }

    return cascade;
}

void hala_cascade_classifier_free(hala_cascade_classifier_t* cascade) {
    if (cascade) {
        if (cascade->thresholds) {
            for (int32_t i = 0; i < cascade->num_stages; i++) {
                if (cascade->thresholds[i]) free(cascade->thresholds[i]);
            }
            free(cascade->thresholds);
        }
        if (cascade->num_features_per_stage) free(cascade->num_features_per_stage);
        if (cascade->stage_thresholds) free(cascade->stage_thresholds);
        free(cascade);
    }
}

/* ======================================================================
 *  MTCNN-style Multi-stage Face Detection
 * ====================================================================== */

hala_face_result_t* hala_detect_faces_mtcnn(
    const hala_array_t* img,
    double min_face_size,
    double scale_factor,
    const double* thresholds)
{
    if (!img || img->ndim != 2) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    std::vector<hala_face_t> faces;

    // Stage 1: Proposal Network (P-Net) - Generate candidate windows
    std::vector<hala_face_bbox_t> proposals;

    int32_t min_size = (int32_t)min_face_size;
    double scale = 1.0;

    while (min_size * scale >= 12) {
        int64_t scaled_h = (int64_t)(H * scale);
        int64_t scaled_w = (int64_t)(W * scale);

        // Resize image
        hala_array_t* scaled_img = hala_resize(img, scaled_h, scaled_w, "bilinear");
        if (!scaled_img) break;

        // Sliding window detection (simplified)
        int32_t stride = 2;
        int32_t win_size = 12;

        for (int64_t y = 0; y <= scaled_h - win_size; y += stride) {
            for (int64_t x = 0; x <= scaled_w - win_size; x += stride) {
                // Extract window and compute features
                double score = 0.0;

                // Simplified: compute average intensity as score
                for (int32_t dy = 0; dy < win_size; dy++) {
                    for (int32_t dx = 0; dx < win_size; dx++) {
                        int64_t idx[] = {y + dy, x + dx};
                        double val;
                        hala_array_get_scalar(scaled_img, idx, &val);
                        score += val;
                    }
                }
                score /= (win_size * win_size);

                if (score > thresholds[0]) {
                    hala_face_bbox_t bbox;
                    bbox.x = (int32_t)(x / scale);
                    bbox.y = (int32_t)(y / scale);
                    bbox.width = (int32_t)(win_size / scale);
                    bbox.height = (int32_t)(win_size / scale);
                    bbox.confidence = score;
                    proposals.push_back(bbox);
                }
            }
        }

        hala_array_decref(scaled_img);
        scale *= scale_factor;
    }

    // Stage 2: Refinement Network (R-Net) - Refine proposals
    std::vector<hala_face_bbox_t> refined;

    for (const auto& prop : proposals) {
        // Extract and resize proposal region
        if (prop.x >= 0 && prop.y >= 0 &&
            prop.x + prop.width <= W && prop.y + prop.height <= H) {

            // Simplified refinement: just keep high-confidence proposals
            if (prop.confidence > thresholds[1]) {
                refined.push_back(prop);
            }
        }
    }

    // Stage 3: Output Network (O-Net) - Final detection and landmarks
    for (const auto& bbox : refined) {
        hala_face_t face;
        face.bbox = bbox;

        // Estimate facial landmarks (simplified: based on bbox)
        double cx = bbox.x + bbox.width / 2.0;
        double cy = bbox.y + bbox.height / 2.0;
        double w = bbox.width;
        double h = bbox.height;

        face.landmarks[0].x = cx - w * 0.2; // left eye
        face.landmarks[0].y = cy - h * 0.15;
        face.landmarks[1].x = cx + w * 0.2; // right eye
        face.landmarks[1].y = cy - h * 0.15;
        face.landmarks[2].x = cx;           // nose
        face.landmarks[2].y = cy;
        face.landmarks[3].x = cx - w * 0.15; // left mouth
        face.landmarks[3].y = cy + h * 0.2;
        face.landmarks[4].x = cx + w * 0.15; // right mouth
        face.landmarks[4].y = cy + h * 0.2;

        face.embedding = NULL;
        face.embedding_dim = 0;

        faces.push_back(face);
    }

    // Create result
    hala_face_result_t* result = (hala_face_result_t*)malloc(sizeof(hala_face_result_t));
    if (!result) return NULL;

    result->num_faces = (int32_t)faces.size();
    result->faces = (hala_face_t*)malloc(sizeof(hala_face_t) * faces.size());
    if (!result->faces) {
        free(result);
        return NULL;
    }

    memcpy(result->faces, faces.data(), sizeof(hala_face_t) * faces.size());
    return result;
}

/* ======================================================================
 *  Face Alignment
 * ====================================================================== */

hala_array_t* hala_align_face(
    const hala_array_t* img,
    const hala_face_landmark_t* landmarks,
    int32_t output_size)
{
    if (!img || !landmarks || img->ndim != 2) return NULL;

    // Compute transformation to align eyes horizontally
    double left_eye_x = landmarks[0].x;
    double left_eye_y = landmarks[0].y;
    double right_eye_x = landmarks[1].x;
    double right_eye_y = landmarks[1].y;

    double dx = right_eye_x - left_eye_x;
    double dy = right_eye_y - left_eye_y;
    double angle = atan2(dy, dx);

    // Compute center point
    double cx = (left_eye_x + right_eye_x) / 2.0;
    double cy = (left_eye_y + right_eye_y) / 2.0;

    // Create aligned face image
    int64_t aligned_shape[] = { output_size, output_size };
    hala_array_t* aligned = hala_array_zeros(2, aligned_shape, HALA_F64);
    if (!aligned) return NULL;

    double cos_a = cos(-angle);
    double sin_a = sin(-angle);
    double scale = output_size / (2.0 * sqrt(dx * dx + dy * dy));

    for (int32_t y = 0; y < output_size; y++) {
        for (int32_t x = 0; x < output_size; x++) {
            // Map to original image coordinates
            double xc = x - output_size / 2.0;
            double yc = y - output_size / 2.0;

            double xs = (xc * cos_a - yc * sin_a) / scale + cx;
            double ys = (xc * sin_a + yc * cos_a) / scale + cy;

            // Bilinear interpolation
            int64_t x0 = (int64_t)floor(xs);
            int64_t y0 = (int64_t)floor(ys);
            double fx = xs - x0;
            double fy = ys - y0;

            if (x0 >= 0 && x0 < img->shape[1] - 1 && y0 >= 0 && y0 < img->shape[0] - 1) {
                int64_t idx00[] = {y0, x0};
                int64_t idx01[] = {y0, x0 + 1};
                int64_t idx10[] = {y0 + 1, x0};
                int64_t idx11[] = {y0 + 1, x0 + 1};

                double v00, v01, v10, v11;
                hala_array_get_scalar(img, idx00, &v00);
                hala_array_get_scalar(img, idx01, &v01);
                hala_array_get_scalar(img, idx10, &v10);
                hala_array_get_scalar(img, idx11, &v11);

                double val = v00 * (1 - fx) * (1 - fy) +
                           v01 * fx * (1 - fy) +
                           v10 * (1 - fx) * fy +
                           v11 * fx * fy;

                int64_t out_idx[] = {y, x};
                hala_array_set_scalar(aligned, out_idx, &val);
            }
        }
    }

    return aligned;
}

/* ======================================================================
 *  Face Recognition - Feature Extraction
 * ====================================================================== */

hala_array_t* hala_extract_face_embedding(
    const hala_array_t* aligned_face,
    int32_t embedding_dim)
{
    if (!aligned_face || aligned_face->ndim != 2) return NULL;

    // Simplified: use HOG-like features as embedding
    int64_t H = aligned_face->shape[0];
    int64_t W = aligned_face->shape[1];

    // Compute gradients
    hala_array_t* gx = hala_sobel(aligned_face, 1);
    hala_array_t* gy = hala_sobel(aligned_face, 0);
    if (!gx || !gy) {
        if (gx) hala_array_decref(gx);
        if (gy) hala_array_decref(gy);
        return NULL;
    }

    // Divide into cells and compute histograms
    int32_t cell_size = 8;
    int32_t num_bins = 9;
    int64_t cells_h = H / cell_size;
    int64_t cells_w = W / cell_size;

    std::vector<double> features;

    for (int64_t cy = 0; cy < cells_h; cy++) {
        for (int64_t cx = 0; cx < cells_w; cx++) {
            std::vector<double> hist(num_bins, 0.0);

            for (int32_t dy = 0; dy < cell_size; dy++) {
                for (int32_t dx = 0; dx < cell_size; dx++) {
                    int64_t y = cy * cell_size + dy;
                    int64_t x = cx * cell_size + dx;

                    if (y < H && x < W) {
                        int64_t idx[] = {y, x};
                        double gx_val, gy_val;
                        hala_array_get_scalar(gx, idx, &gx_val);
                        hala_array_get_scalar(gy, idx, &gy_val);

                        double mag = sqrt(gx_val * gx_val + gy_val * gy_val);
                        double angle = atan2(gy_val, gx_val);
                        if (angle < 0) angle += M_PI;

                        int32_t bin = (int32_t)(angle * num_bins / M_PI) % num_bins;
                        hist[bin] += mag;
                    }
                }
            }

            // L2 normalize
            double norm = 0.0;
            for (double v : hist) norm += v * v;
            norm = sqrt(norm + 1e-6);

            for (double v : hist) {
                features.push_back(v / norm);
            }
        }
    }

    hala_array_decref(gx);
    hala_array_decref(gy);

    // Resize to target embedding dimension
    int64_t emb_shape[] = { embedding_dim };
    hala_array_t* embedding = hala_array_zeros(1, emb_shape, HALA_F64);
    if (!embedding) return NULL;

    for (int32_t i = 0; i < embedding_dim && i < (int32_t)features.size(); i++) {
        hala_array_set_f64(embedding, i, features[i]);
    }

    return embedding;
}

/* ======================================================================
 *  Face Comparison
 * ====================================================================== */

double hala_compare_faces(
    const hala_array_t* embedding1,
    const hala_array_t* embedding2)
{
    if (!embedding1 || !embedding2) return 0.0;
    if (embedding1->ndim != 1 || embedding2->ndim != 1) return 0.0;
    if (embedding1->shape[0] != embedding2->shape[0]) return 0.0;

    int64_t dim = embedding1->shape[0];

    // Compute cosine similarity
    double dot = 0.0, norm1 = 0.0, norm2 = 0.0;

    for (int64_t i = 0; i < dim; i++) {
        double v1 = hala_array_get_f64(embedding1, i);
        double v2 = hala_array_get_f64(embedding2, i);

        dot += v1 * v2;
        norm1 += v1 * v1;
        norm2 += v2 * v2;
    }

    norm1 = sqrt(norm1);
    norm2 = sqrt(norm2);

    if (norm1 < 1e-6 || norm2 < 1e-6) return 0.0;

    return dot / (norm1 * norm2);
}

double hala_face_distance(
    const hala_array_t* embedding1,
    const hala_array_t* embedding2)
{
    if (!embedding1 || !embedding2) return 1e9;
    if (embedding1->ndim != 1 || embedding2->ndim != 1) return 1e9;
    if (embedding1->shape[0] != embedding2->shape[0]) return 1e9;

    int64_t dim = embedding1->shape[0];
    double dist = 0.0;

    for (int64_t i = 0; i < dim; i++) {
        double v1 = hala_array_get_f64(embedding1, i);
        double v2 = hala_array_get_f64(embedding2, i);
        double diff = v1 - v2;
        dist += diff * diff;
    }

    return sqrt(dist);
}

/* ======================================================================
 *  Face Verification
 * ====================================================================== */

bool hala_verify_face(
    const hala_array_t* embedding1,
    const hala_array_t* embedding2,
    double threshold)
{
    double similarity = hala_compare_faces(embedding1, embedding2);
    return similarity >= threshold;
}

/* ======================================================================
 *  Face Database Matching
 * ====================================================================== */

typedef struct {
    int32_t num_faces;
    hala_array_t** embeddings;
    char** labels;
} hala_face_database_t;

hala_face_database_t* hala_face_database_create(int32_t capacity) {
    hala_face_database_t* db = (hala_face_database_t*)malloc(sizeof(hala_face_database_t));
    if (!db) return NULL;

    db->num_faces = 0;
    db->embeddings = (hala_array_t**)calloc(capacity, sizeof(hala_array_t*));
    db->labels = (char**)calloc(capacity, sizeof(char*));

    if (!db->embeddings || !db->labels) {
        if (db->embeddings) free(db->embeddings);
        if (db->labels) free(db->labels);
        free(db);
        return NULL;
    }

    return db;
}

void hala_face_database_free(hala_face_database_t* db) {
    if (db) {
        if (db->embeddings) {
            for (int32_t i = 0; i < db->num_faces; i++) {
                if (db->embeddings[i]) hala_array_decref(db->embeddings[i]);
            }
            free(db->embeddings);
        }
        if (db->labels) {
            for (int32_t i = 0; i < db->num_faces; i++) {
                if (db->labels[i]) free(db->labels[i]);
            }
            free(db->labels);
        }
        free(db);
    }
}

int32_t hala_face_database_search(
    const hala_face_database_t* db,
    const hala_array_t* query_embedding,
    double* best_similarity)
{
    if (!db || !query_embedding) return -1;

    int32_t best_idx = -1;
    double best_sim = -1.0;

    for (int32_t i = 0; i < db->num_faces; i++) {
        double sim = hala_compare_faces(query_embedding, db->embeddings[i]);
        if (sim > best_sim) {
            best_sim = sim;
            best_idx = i;
        }
    }

    if (best_similarity) *best_similarity = best_sim;
    return best_idx;
}

/* ======================================================================
 *  Cleanup
 * ====================================================================== */

void hala_face_result_free(hala_face_result_t* result) {
    if (result) {
        if (result->faces) {
            for (int32_t i = 0; i < result->num_faces; i++) {
                if (result->faces[i].embedding) {
                    free(result->faces[i].embedding);
                }
            }
            free(result->faces);
        }
        free(result);
    }
}

} /* extern "C" */
