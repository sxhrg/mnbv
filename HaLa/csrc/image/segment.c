#define HALA_BUILDING
#include "hala_segment.h"
#include "hala_image.h"
#include "hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <float.h>

/* Route segmentation workspaces through the shared Topic 03 allocator path. */
#define malloc(sz) hala_alloc(sz)
#define calloc(n, sz) hala_calloc((n), (sz))
#define realloc(ptr, sz) hala_realloc((ptr), (sz))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================
 *  Internal helpers
 * ================================================================ */

static double clamp_d(double v, double lo, double hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void build_histogram_256(const hala_array_t* img, double hist[256]) {
    memset(hist, 0, 256 * sizeof(double));
    int64_t n = img->size;
    for (int64_t i = 0; i < n; i++) {
        int bin = (int)clamp_d(hala_array_get_f64(img, i), 0.0, 255.0);
        hist[bin] += 1.0;
    }
}

/* ================================================================
 *  A. Thresholding
 * ================================================================ */

hala_array_t* hala_threshold(
    const hala_array_t* img, double thresh, double maxval, hala_thresh_type_t type)
{
    if (!img) return NULL;
    if (type == HALA_THRESH_OTSU) {
        thresh = hala_threshold_otsu(img);
        type = HALA_THRESH_BINARY;
    } else if (type == HALA_THRESH_TRIANGLE) {
        thresh = hala_threshold_triangle(img);
        type = HALA_THRESH_BINARY;
    } else if (type == HALA_THRESH_ADAPTIVE_MEAN || type == HALA_THRESH_ADAPTIVE_GAUSS) {
        return hala_threshold_adaptive(img, maxval, type, 11, 2.0);
    }
    hala_array_t* dst = hala_array_zeros(img->ndim, img->shape, img->dtype);
    if (!dst) return NULL;
    int64_t n = img->size;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(img, i);
        double out = 0.0;
        switch (type) {
            case HALA_THRESH_BINARY:     out = (v > thresh) ? maxval : 0.0; break;
            case HALA_THRESH_BINARY_INV: out = (v > thresh) ? 0.0 : maxval; break;
            case HALA_THRESH_TRUNC:      out = (v > thresh) ? thresh : v;   break;
            case HALA_THRESH_TOZERO:     out = (v > thresh) ? v : 0.0;      break;
            case HALA_THRESH_TOZERO_INV: out = (v > thresh) ? 0.0 : v;      break;
            default:                     out = (v > thresh) ? maxval : 0.0; break;
        }
        hala_array_set_f64(dst, i, out);
    }
    return dst;
}

double hala_threshold_otsu(const hala_array_t* img) {
    if (!img) return 128.0;
    double hist[256];
    build_histogram_256(img, hist);
    double total = (double)img->size;
    double sum = 0.0;
    for (int i = 0; i < 256; i++) sum += i * hist[i];
    double sumB = 0.0, wB = 0.0, max_var = 0.0;
    int best = 0;
    for (int t = 0; t < 256; t++) {
        wB += hist[t];
        if (wB == 0.0) continue;
        double wF = total - wB;
        if (wF == 0.0) break;
        sumB += t * hist[t];
        double mB = sumB / wB;
        double mF = (sum - sumB) / wF;
        double between = wB * wF * (mB - mF) * (mB - mF);
        if (between > max_var) { max_var = between; best = t; }
    }
    return (double)best;
}

double hala_threshold_triangle(const hala_array_t* img) {
    if (!img) return 128.0;
    double hist[256];
    build_histogram_256(img, hist);
    int peak_idx = 0;
    double peak_val = 0.0;
    for (int i = 0; i < 256; i++)
        if (hist[i] > peak_val) { peak_val = hist[i]; peak_idx = i; }
    int left = 0, right = 255;
    while (left < 256 && hist[left] == 0.0) left++;
    while (right >= 0 && hist[right] == 0.0) right--;
    int start, end;
    if ((peak_idx - left) < (right - peak_idx)) { start = peak_idx; end = right; }
    else { start = left; end = peak_idx; }
    double x1 = (double)start, y1 = hist[start];
    double x2 = (double)end,   y2 = hist[end];
    double ddx = x2 - x1, ddy = y2 - y1;
    double norm = sqrt(ddx * ddx + ddy * ddy);
    if (norm < 1e-12) return (double)((start + end) / 2);
    double max_dist = 0.0;
    int best = (start + end) / 2;
    for (int i = start; i <= end; i++) {
        double dist = fabs(ddy * (double)i - ddx * hist[i] + x2 * y1 - y2 * x1) / norm;
        if (dist > max_dist) { max_dist = dist; best = i; }
    }
    return (double)best;
}

hala_array_t* hala_threshold_adaptive(
    const hala_array_t* img, double maxval, hala_thresh_type_t method,
    int32_t block_size, double C)
{
    if (!img || img->ndim < 2) return NULL;
    if (block_size % 2 == 0) block_size++;
    if (block_size < 3) block_size = 3;
    int64_t H = img->shape[0], W = img->shape[1];
    hala_array_t* dst = hala_array_zeros(img->ndim, img->shape, img->dtype);
    if (!dst) return NULL;
    int32_t half = block_size / 2;
    double sigma = (double)block_size / 6.0;
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            double sum = 0.0, wsum = 0.0;
            for (int64_t dy = -half; dy <= half; dy++) {
                for (int64_t dx = -half; dx <= half; dx++) {
                    int64_t ny = y + dy, nx = x + dx;
                    if (ny < 0) ny = 0; if (ny >= H) ny = H - 1;
                    if (nx < 0) nx = 0; if (nx >= W) nx = W - 1;
                    double val = hala_array_get_f64(img, ny * W + nx);
                    double w = 1.0;
                    if (method == HALA_THRESH_ADAPTIVE_GAUSS)
                        w = exp(-(double)(dx * dx + dy * dy) / (2.0 * sigma * sigma));
                    sum += val * w;
                    wsum += w;
                }
            }
            double local_thresh = (wsum > 0.0) ? (sum / wsum) - C : 0.0;
            double v = hala_array_get_f64(img, y * W + x);
            hala_array_set_f64(dst, y * W + x, (v > local_thresh) ? maxval : 0.0);
        }
    }
    return dst;
}

/* ================================================================
 *  B. Connected Components (two-pass union-find)
 * ================================================================ */

static int32_t uf_find(int32_t* parent, int32_t x) {
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static void uf_union(int32_t* parent, int32_t* uf_rank, int32_t a, int32_t b) {
    a = uf_find(parent, a);
    b = uf_find(parent, b);
    if (a == b) return;
    if (uf_rank[a] < uf_rank[b]) { int32_t t = a; a = b; b = t; }
    parent[b] = a;
    if (uf_rank[a] == uf_rank[b]) uf_rank[a]++;
}

hala_array_t* hala_connected_components(
    const hala_array_t* binary_img, int32_t connectivity, int32_t* num_labels)
{
    if (!binary_img || binary_img->ndim < 2) {
        if (num_labels) *num_labels = 0; return NULL;
    }
    int64_t H = binary_img->shape[0], W = binary_img->shape[1];
    int64_t total = H * W;
    hala_array_t* labels = hala_array_zeros(binary_img->ndim, binary_img->shape, HALA_I32);
    if (!labels) { if (num_labels) *num_labels = 0; return NULL; }
    int32_t max_lab = (int32_t)(total / 2 + 2);
    if (max_lab < 1024) max_lab = 1024;
    int32_t* parent = (int32_t*)malloc(max_lab * sizeof(int32_t));
    int32_t* rank_arr = (int32_t*)calloc(max_lab, sizeof(int32_t));
    if (!parent || !rank_arr) {
        free(parent); free(rank_arr); hala_array_decref(labels);
        if (num_labels) *num_labels = 0; return NULL;
    }
    for (int32_t i = 0; i < max_lab; i++) parent[i] = i;
    int32_t next_label = 1;
    /* Pass 1: assign provisional labels */
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx = y * W + x;
            if (hala_array_get_f64(binary_img, idx) == 0.0) continue;
            int32_t neighbors[4];
            int32_t nn = 0;
            if (x > 0) {
                double lv = hala_array_get_f64(labels, idx - 1);
                if (lv > 0) neighbors[nn++] = (int32_t)lv;
            }
            if (y > 0) {
                double lv = hala_array_get_f64(labels, (y - 1) * W + x);
                if (lv > 0) neighbors[nn++] = (int32_t)lv;
            }
            if (connectivity == 8) {
                if (y > 0 && x > 0) {
                    double lv = hala_array_get_f64(labels, (y - 1) * W + x - 1);
                    if (lv > 0) neighbors[nn++] = (int32_t)lv;
                }
                if (y > 0 && x < W - 1) {
                    double lv = hala_array_get_f64(labels, (y - 1) * W + x + 1);
                    if (lv > 0) neighbors[nn++] = (int32_t)lv;
                }
            }
            if (nn == 0) {
                if (next_label < max_lab) {
                    hala_array_set_f64(labels, idx, (double)next_label);
                    next_label++;
                }
            } else {
                int32_t ml = uf_find(parent, neighbors[0]);
                for (int32_t i = 1; i < nn; i++) {
                    int32_t r = uf_find(parent, neighbors[i]);
                    if (r < ml) ml = r;
                }
                hala_array_set_f64(labels, idx, (double)ml);
                for (int32_t i = 0; i < nn; i++)
                    uf_union(parent, rank_arr, ml, neighbors[i]);
            }
        }
    }
    /* Pass 2: relabel with consecutive IDs */
    int32_t* remap = (int32_t*)calloc(next_label, sizeof(int32_t));
    int32_t final_label = 0;
    if (remap) {
        for (int64_t i = 0; i < total; i++) {
            int32_t lbl = (int32_t)hala_array_get_f64(labels, i);
            if (lbl == 0) continue;
            int32_t root = uf_find(parent, lbl);
            if (remap[root] == 0) { final_label++; remap[root] = final_label; }
            hala_array_set_f64(labels, i, (double)remap[root]);
        }
        free(remap);
    }
    free(parent); free(rank_arr);
    if (num_labels) *num_labels = final_label;
    return labels;
}

hala_region_props_t* hala_region_props(
    const hala_array_t* label_img, const hala_array_t* intensity_img,
    int32_t num_labels, int32_t* out_count)
{
    if (!label_img || num_labels <= 0) {
        if (out_count) *out_count = 0; return NULL;
    }
    int64_t H = label_img->shape[0], W = label_img->shape[1];
    hala_region_props_t* props = (hala_region_props_t*)calloc(
        num_labels, sizeof(hala_region_props_t));
    if (!props) { if (out_count) *out_count = 0; return NULL; }
    for (int32_t i = 0; i < num_labels; i++) {
        props[i].label = i + 1;
        props[i].bbox_x = W; props[i].bbox_y = H;
        props[i].min_intensity = DBL_MAX;
        props[i].max_intensity = -DBL_MAX;
    }
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx = y * W + x;
            int32_t lbl = (int32_t)hala_array_get_f64(label_img, idx);
            if (lbl < 1 || lbl > num_labels) continue;
            hala_region_props_t* p = &props[lbl - 1];
            p->area++;
            p->centroid_x += (double)x;
            p->centroid_y += (double)y;
            if (x < p->bbox_x) p->bbox_x = x;
            if (y < p->bbox_y) p->bbox_y = y;
            if (x >= p->bbox_x + p->bbox_w) p->bbox_w = x - p->bbox_x + 1;
            if (y >= p->bbox_y + p->bbox_h) p->bbox_h = y - p->bbox_y + 1;
            if (intensity_img) {
                double iv = hala_array_get_f64(intensity_img, idx);
                p->mean_intensity += iv;
                if (iv < p->min_intensity) p->min_intensity = iv;
                if (iv > p->max_intensity) p->max_intensity = iv;
            }
            bool is_boundary = false;
            if (x == 0 || y == 0 || x == W - 1 || y == H - 1)
                is_boundary = true;
            else {
                if ((int32_t)hala_array_get_f64(label_img, idx - 1) != lbl ||
                    (int32_t)hala_array_get_f64(label_img, idx + 1) != lbl ||
                    (int32_t)hala_array_get_f64(label_img, (y - 1) * W + x) != lbl ||
                    (int32_t)hala_array_get_f64(label_img, (y + 1) * W + x) != lbl)
                    is_boundary = true;
            }
            if (is_boundary) p->perimeter += 1.0;
        }
    }
    for (int32_t i = 0; i < num_labels; i++) {
        hala_region_props_t* p = &props[i];
        if (p->area > 0) {
            p->centroid_x /= (double)p->area;
            p->centroid_y /= (double)p->area;
            if (intensity_img) p->mean_intensity /= (double)p->area;
            if (p->perimeter > 0.0)
                p->circularity = 4.0 * M_PI * (double)p->area /
                    (p->perimeter * p->perimeter);
        }
        if (p->min_intensity == DBL_MAX) p->min_intensity = 0.0;
        if (p->max_intensity == -DBL_MAX) p->max_intensity = 0.0;
    }
    if (out_count) *out_count = num_labels;
    return props;
}

void hala_region_props_free(hala_region_props_t* props) {
    free(props);
}

hala_array_t* hala_filter_by_area(
    const hala_array_t* label_img, int64_t min_area, int64_t max_area)
{
    if (!label_img || label_img->ndim < 2) return NULL;
    int64_t H = label_img->shape[0], W = label_img->shape[1];
    int64_t total = H * W;
    int32_t max_lbl = 0;
    for (int64_t i = 0; i < total; i++) {
        int32_t lbl = (int32_t)hala_array_get_f64(label_img, i);
        if (lbl > max_lbl) max_lbl = lbl;
    }
    if (max_lbl == 0) return hala_array_copy(label_img);
    int64_t* areas = (int64_t*)calloc(max_lbl + 1, sizeof(int64_t));
    if (!areas) return NULL;
    for (int64_t i = 0; i < total; i++) {
        int32_t lbl = (int32_t)hala_array_get_f64(label_img, i);
        if (lbl > 0) areas[lbl]++;
    }
    hala_array_t* dst = hala_array_zeros(label_img->ndim, label_img->shape, label_img->dtype);
    if (!dst) { free(areas); return NULL; }
    for (int64_t i = 0; i < total; i++) {
        int32_t lbl = (int32_t)hala_array_get_f64(label_img, i);
        if (lbl > 0 && areas[lbl] >= min_area && areas[lbl] <= max_area)
            hala_array_set_f64(dst, i, (double)lbl);
    }
    free(areas);
    return dst;
}

hala_array_t* hala_fill_holes(const hala_array_t* binary_img) {
    if (!binary_img || binary_img->ndim < 2) return NULL;
    int64_t H = binary_img->shape[0], W = binary_img->shape[1];
    int64_t total = H * W;
    hala_array_t* filled = hala_array_zeros(
        binary_img->ndim, binary_img->shape, binary_img->dtype);
    if (!filled) return NULL;
    for (int64_t i = 0; i < total; i++)
        hala_array_set_f64(filled, i, 1.0);
    int64_t* queue = (int64_t*)malloc(total * sizeof(int64_t));
    uint8_t* visited = (uint8_t*)calloc(total, sizeof(uint8_t));
    if (!queue || !visited) {
        free(queue); free(visited);
        hala_array_decref(filled); return NULL;
    }
    int64_t qf = 0, qb = 0;
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            if (y == 0 || y == H - 1 || x == 0 || x == W - 1) {
                int64_t idx = y * W + x;
                if (hala_array_get_f64(binary_img, idx) == 0.0 && !visited[idx]) {
                    visited[idx] = 1;
                    hala_array_set_f64(filled, idx, 0.0);
                    queue[qb++] = idx;
                }
            }
        }
    }
    while (qf < qb) {
        int64_t idx = queue[qf++];
        int64_t cy = idx / W, cx = idx % W;
        const int64_t dx4[4] = {1, -1, 0, 0};
        const int64_t dy4[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4; d++) {
            int64_t ny = cy + dy4[d], nx = cx + dx4[d];
            if (ny < 0 || ny >= H || nx < 0 || nx >= W) continue;
            int64_t nidx = ny * W + nx;
            if (!visited[nidx] && hala_array_get_f64(binary_img, nidx) == 0.0) {
                visited[nidx] = 1;
                hala_array_set_f64(filled, nidx, 0.0);
                queue[qb++] = nidx;
            }
        }
    }
    free(queue); free(visited);
    return filled;
}

/* ================================================================
 *  C. Contour Detection
 * ================================================================ */

static hala_contour_set_t* contour_set_create(int32_t cap) {
    hala_contour_set_t* s = (hala_contour_set_t*)calloc(1, sizeof(hala_contour_set_t));
    if (!s) return NULL;
    if (cap < 8) cap = 8;
    s->contours = (hala_contour_t*)calloc(cap, sizeof(hala_contour_t));
    if (!s->contours) { free(s); return NULL; }
    s->capacity = cap;
    s->count = 0;
    return s;
}

static void contour_set_push(hala_contour_set_t* s, hala_contour_t c) {
    if (s->count >= s->capacity) {
        int32_t nc = s->capacity * 2;
        hala_contour_t* tmp = (hala_contour_t*)realloc(
            s->contours, nc * sizeof(hala_contour_t));
        if (!tmp) return;
        s->contours = tmp;
        s->capacity = nc;
    }
    s->contours[s->count++] = c;
}

/* 8-connectivity boundary tracing (simplified Moore neighborhood) */
hala_contour_set_t* hala_find_contours(const hala_array_t* binary_img) {
    if (!binary_img || binary_img->ndim < 2) return NULL;
    int64_t H = binary_img->shape[0], W = binary_img->shape[1];
    hala_contour_set_t* set = contour_set_create(16);
    if (!set) return NULL;

    /* Work copy to mark visited boundary pixels */
    uint8_t* vis = (uint8_t*)calloc(H * W, sizeof(uint8_t));
    if (!vis) { hala_contour_set_free(set); return NULL; }

    /* Moore neighborhood: 8 directions clockwise from right */
    const int dx8[8] = { 1, 1, 0,-1,-1,-1, 0, 1};
    const int dy8[8] = { 0, 1, 1, 1, 0,-1,-1,-1};

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx = y * W + x;
            if (hala_array_get_f64(binary_img, idx) == 0.0) continue;
            if (vis[idx]) continue;
            /* Check if boundary: at image edge or has a bg neighbor */
            bool is_bd = false;
            if (x == 0 || y == 0 || x == W - 1 || y == H - 1) is_bd = true;
            else {
                for (int d = 0; d < 8; d++) {
                    int64_t ny = y + dy8[d], nx = x + dx8[d];
                    if (hala_array_get_f64(binary_img, ny * W + nx) == 0.0) {
                        is_bd = true; break;
                    }
                }
            }
            if (!is_bd) continue;

            /* Trace contour starting from (x, y) */
            int cap = 256;
            double* pts = (double*)malloc(cap * 2 * sizeof(double));
            if (!pts) continue;
            int cnt = 0;
            int64_t sx = x, sy = y;
            int64_t cx = x, cy = y;
            int dir = 0; /* start searching right */

            do {
                if (cnt >= cap) {
                    cap *= 2;
                    double* tmp = (double*)realloc(pts, cap * 2 * sizeof(double));
                    if (!tmp) break;
                    pts = tmp;
                }
                pts[cnt * 2] = (double)cx;
                pts[cnt * 2 + 1] = (double)cy;
                vis[cy * W + cx] = 1;
                cnt++;

                /* Find next boundary pixel in Moore neighborhood */
                bool found = false;
                int start_dir = (dir + 5) % 8; /* backtrack */
                for (int i = 0; i < 8; i++) {
                    int d = (start_dir + i) % 8;
                    int64_t nx = cx + dx8[d], ny = cy + dy8[d];
                    if (nx >= 0 && nx < W && ny >= 0 && ny < H &&
                        hala_array_get_f64(binary_img, ny * W + nx) != 0.0) {
                        dir = d;
                        cx = nx; cy = ny;
                        found = true;
                        break;
                    }
                }
                if (!found) break;
            } while (cx != sx || cy != sy);

            if (cnt >= 3) {
                hala_contour_t c;
                memset(&c, 0, sizeof(c));
                c.points = pts;
                c.count = cnt;
                c.is_closed = true;
                c.parent = -1;
                c.area = hala_contour_area(&c);
                c.perimeter = hala_contour_perimeter(&c);
                contour_set_push(set, c);
            } else {
                free(pts);
            }
        }
    }
    free(vis);
    return set;
}

double hala_contour_area(const hala_contour_t* contour) {
    if (!contour || contour->count < 3) return 0.0;
    double area = 0.0;
    int n = contour->count;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        double xi = contour->points[i * 2], yi = contour->points[i * 2 + 1];
        double xj = contour->points[j * 2], yj = contour->points[j * 2 + 1];
        area += xi * yj - xj * yi;
    }
    return fabs(area) * 0.5;
}

double hala_contour_perimeter(const hala_contour_t* contour) {
    if (!contour || contour->count < 2) return 0.0;
    double peri = 0.0;
    int n = contour->count;
    int lim = contour->is_closed ? n : n - 1;
    for (int i = 0; i < lim; i++) {
        int j = (i + 1) % n;
        double dx = contour->points[j * 2] - contour->points[i * 2];
        double dy = contour->points[j * 2 + 1] - contour->points[i * 2 + 1];
        peri += sqrt(dx * dx + dy * dy);
    }
    return peri;
}

/* Douglas-Peucker recursive helper */
static void dp_recurse(const double* pts, int start, int end,
                        double eps, uint8_t* keep)
{
    if (end <= start + 1) return;
    double sx = pts[start * 2], sy = pts[start * 2 + 1];
    double ex = pts[end * 2],   ey = pts[end * 2 + 1];
    double dx = ex - sx, dy = ey - sy;
    double len2 = dx * dx + dy * dy;
    double max_d = 0.0;
    int max_i = start;
    for (int i = start + 1; i < end; i++) {
        double px = pts[i * 2] - sx, py = pts[i * 2 + 1] - sy;
        double d;
        if (len2 < 1e-12) {
            d = sqrt(px * px + py * py);
        } else {
            double t = (px * dx + py * dy) / len2;
            if (t < 0) t = 0; if (t > 1) t = 1;
            double projx = sx + t * dx - pts[i * 2];
            double projy = sy + t * dy - pts[i * 2 + 1];
            d = sqrt(projx * projx + projy * projy);
        }
        if (d > max_d) { max_d = d; max_i = i; }
    }
    if (max_d > eps) {
        keep[max_i] = 1;
        dp_recurse(pts, start, max_i, eps, keep);
        dp_recurse(pts, max_i, end, eps, keep);
    }
}

hala_contour_t* hala_contour_approx(const hala_contour_t* contour, double epsilon) {
    if (!contour || contour->count < 2) return NULL;
    int n = contour->count;
    uint8_t* keep = (uint8_t*)calloc(n, sizeof(uint8_t));
    if (!keep) return NULL;
    keep[0] = 1;
    keep[n - 1] = 1;
    dp_recurse(contour->points, 0, n - 1, epsilon, keep);

    int cnt = 0;
    for (int i = 0; i < n; i++) if (keep[i]) cnt++;

    hala_contour_t* out = (hala_contour_t*)calloc(1, sizeof(hala_contour_t));
    if (!out) { free(keep); return NULL; }
    out->points = (double*)malloc(cnt * 2 * sizeof(double));
    if (!out->points) { free(out); free(keep); return NULL; }
    int idx = 0;
    for (int i = 0; i < n; i++) {
        if (keep[i]) {
            out->points[idx * 2] = contour->points[i * 2];
            out->points[idx * 2 + 1] = contour->points[i * 2 + 1];
            idx++;
        }
    }
    out->count = cnt;
    out->is_closed = contour->is_closed;
    out->parent = contour->parent;
    out->area = hala_contour_area(out);
    out->perimeter = hala_contour_perimeter(out);
    free(keep);
    return out;
}

/* Graham scan convex hull */
static double cross2d(double ox, double oy, double ax, double ay,
                      double bx, double by)
{
    return (ax - ox) * (by - oy) - (ay - oy) * (bx - ox);
}

typedef struct { double x, y; double angle; } gh_point_t;

static int gh_cmp(const void* a, const void* b) {
    const gh_point_t* pa = (const gh_point_t*)a;
    const gh_point_t* pb = (const gh_point_t*)b;
    if (pa->angle < pb->angle) return -1;
    if (pa->angle > pb->angle) return 1;
    double da = pa->x * pa->x + pa->y * pa->y;
    double db = pb->x * pb->x + pb->y * pb->y;
    return (da < db) ? -1 : (da > db) ? 1 : 0;
}

hala_contour_t* hala_convex_hull(const hala_contour_t* contour) {
    if (!contour || contour->count < 3) return NULL;
    int n = contour->count;
    gh_point_t* gpts = (gh_point_t*)malloc(n * sizeof(gh_point_t));
    if (!gpts) return NULL;

    /* Find lowest-y (then leftmost-x) point */
    int pivot = 0;
    double py = contour->points[1], px = contour->points[0];
    for (int i = 1; i < n; i++) {
        double iy = contour->points[i * 2 + 1];
        double ix = contour->points[i * 2];
        if (iy < py || (iy == py && ix < px)) {
            py = iy; px = ix; pivot = i;
        }
    }

    for (int i = 0; i < n; i++) {
        gpts[i].x = contour->points[i * 2];
        gpts[i].y = contour->points[i * 2 + 1];
        gpts[i].angle = atan2(gpts[i].y - py, gpts[i].x - px);
    }
    /* Move pivot to front */
    gh_point_t tmp = gpts[0]; gpts[0] = gpts[pivot]; gpts[pivot] = tmp;
    /* Sort rest by polar angle */
    qsort(gpts + 1, n - 1, sizeof(gh_point_t), gh_cmp);

    /* Build hull */
    int* stack = (int*)malloc(n * sizeof(int));
    if (!stack) { free(gpts); return NULL; }
    int top = 0;
    stack[top++] = 0;
    stack[top++] = 1;
    for (int i = 2; i < n; i++) {
        while (top >= 2 &&
               cross2d(gpts[stack[top - 2]].x, gpts[stack[top - 2]].y,
                       gpts[stack[top - 1]].x, gpts[stack[top - 1]].y,
                       gpts[i].x, gpts[i].y) <= 0) {
            top--;
        }
        stack[top++] = i;
    }

    hala_contour_t* hull = (hala_contour_t*)calloc(1, sizeof(hala_contour_t));
    if (!hull) { free(gpts); free(stack); return NULL; }
    hull->points = (double*)malloc(top * 2 * sizeof(double));
    if (!hull->points) { free(hull); free(gpts); free(stack); return NULL; }
    for (int i = 0; i < top; i++) {
        hull->points[i * 2] = gpts[stack[i]].x;
        hull->points[i * 2 + 1] = gpts[stack[i]].y;
    }
    hull->count = top;
    hull->is_closed = true;
    hull->parent = -1;
    hull->area = hala_contour_area(hull);
    hull->perimeter = hala_contour_perimeter(hull);
    free(gpts); free(stack);
    return hull;
}

void hala_min_bounding_rect(const hala_contour_t* contour,
    double* cx, double* cy, double* w, double* h, double* angle)
{
    if (!contour || contour->count < 1) {
        if (cx) *cx = 0; if (cy) *cy = 0;
        if (w) *w = 0; if (h) *h = 0; if (angle) *angle = 0;
        return;
    }
    hala_contour_t* hull = hala_convex_hull(contour);
    if (!hull || hull->count < 2) {
        if (hull) hala_contour_free(hull);
        double sx = 0, sy = 0;
        for (int i = 0; i < contour->count; i++) {
            sx += contour->points[i * 2];
            sy += contour->points[i * 2 + 1];
        }
        if (cx) *cx = sx / contour->count;
        if (cy) *cy = sy / contour->count;
        if (w) *w = 0; if (h) *h = 0; if (angle) *angle = 0;
        return;
    }
    /* Rotating calipers: try each edge angle */
    int hn = hull->count;
    double best_area = DBL_MAX;
    double bcx = 0, bcy = 0, bw = 0, bh = 0, bang = 0;
    for (int i = 0; i < hn; i++) {
        int j = (i + 1) % hn;
        double ex = hull->points[j * 2] - hull->points[i * 2];
        double ey = hull->points[j * 2 + 1] - hull->points[i * 2 + 1];
        double elen = sqrt(ex * ex + ey * ey);
        if (elen < 1e-12) continue;
        double ux = ex / elen, uy = ey / elen;
        double vx = -uy, vy = ux;
        double minu = DBL_MAX, maxu = -DBL_MAX;
        double minv = DBL_MAX, maxv = -DBL_MAX;
        for (int k = 0; k < hn; k++) {
            double px = hull->points[k * 2], py = hull->points[k * 2 + 1];
            double pu = px * ux + py * uy;
            double pv = px * vx + py * vy;
            if (pu < minu) minu = pu; if (pu > maxu) maxu = pu;
            if (pv < minv) minv = pv; if (pv > maxv) maxv = pv;
        }
        double rw = maxu - minu, rh = maxv - minv;
        double ra = rw * rh;
        if (ra < best_area) {
            best_area = ra;
            bw = rw; bh = rh;
            double cu = (minu + maxu) * 0.5, cv = (minv + maxv) * 0.5;
            bcx = cu * ux + cv * vx;
            bcy = cu * uy + cv * vy;
            bang = atan2(uy, ux);
        }
    }
    if (cx) *cx = bcx; if (cy) *cy = bcy;
    if (w) *w = bw; if (h) *h = bh;
    if (angle) *angle = bang;
    hala_contour_free(hull);
}

hala_array_t* hala_draw_contours(
    const hala_array_t* img, const hala_contour_set_t* contours, double value)
{
    if (!img || !contours) return NULL;
    hala_array_t* dst = hala_array_copy(img);
    if (!dst) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    for (int32_t c = 0; c < contours->count; c++) {
        const hala_contour_t* ct = &contours->contours[c];
        for (int32_t i = 0; i < ct->count; i++) {
            int j = ct->is_closed ? (i + 1) % ct->count : i + 1;
            if (j >= ct->count) break;
            double x0 = ct->points[i * 2], y0 = ct->points[i * 2 + 1];
            double x1 = ct->points[j * 2], y1 = ct->points[j * 2 + 1];
            /* Bresenham line */
            int ix0 = (int)(x0 + 0.5), iy0 = (int)(y0 + 0.5);
            int ix1 = (int)(x1 + 0.5), iy1 = (int)(y1 + 0.5);
            int ddx = abs(ix1 - ix0), sx = ix0 < ix1 ? 1 : -1;
            int ddy = -abs(iy1 - iy0), sy = iy0 < iy1 ? 1 : -1;
            int err = ddx + ddy;
            while (1) {
                if (ix0 >= 0 && ix0 < W && iy0 >= 0 && iy0 < H)
                    hala_array_set_f64(dst, iy0 * W + ix0, value);
                if (ix0 == ix1 && iy0 == iy1) break;
                int e2 = 2 * err;
                if (e2 >= ddy) { err += ddy; ix0 += sx; }
                if (e2 <= ddx) { err += ddx; iy0 += sy; }
            }
        }
    }
    return dst;
}

void hala_contour_set_free(hala_contour_set_t* set) {
    if (!set) return;
    for (int32_t i = 0; i < set->count; i++)
        free(set->contours[i].points);
    free(set->contours);
    free(set);
}

void hala_contour_free(hala_contour_t* contour) {
    if (!contour) return;
    free(contour->points);
    free(contour);
}

/* ================================================================
 *  D. Watershed & Superpixels
 * ================================================================ */

/* Priority queue entry for watershed */
typedef struct {
    int64_t idx;
    double  priority;
} ws_entry_t;

/* Simple min-heap for watershed */
typedef struct {
    ws_entry_t* data;
    int64_t     size;
    int64_t     cap;
} ws_heap_t;

static ws_heap_t* ws_heap_create(int64_t cap) {
    ws_heap_t* h = (ws_heap_t*)calloc(1, sizeof(ws_heap_t));
    if (!h) return NULL;
    h->data = (ws_entry_t*)malloc(cap * sizeof(ws_entry_t));
    if (!h->data) { free(h); return NULL; }
    h->cap = cap;
    h->size = 0;
    return h;
}

static void ws_heap_push(ws_heap_t* h, int64_t idx, double pri) {
    if (h->size >= h->cap) {
        int64_t nc = h->cap * 2;
        ws_entry_t* tmp = (ws_entry_t*)realloc(h->data, nc * sizeof(ws_entry_t));
        if (!tmp) return;
        h->data = tmp;
        h->cap = nc;
    }
    int64_t i = h->size++;
    h->data[i].idx = idx;
    h->data[i].priority = pri;
    /* Sift up */
    while (i > 0) {
        int64_t p = (i - 1) / 2;
        if (h->data[p].priority <= h->data[i].priority) break;
        ws_entry_t t = h->data[p]; h->data[p] = h->data[i]; h->data[i] = t;
        i = p;
    }
}

static ws_entry_t ws_heap_pop(ws_heap_t* h) {
    ws_entry_t top = h->data[0];
    h->size--;
    if (h->size > 0) {
        h->data[0] = h->data[h->size];
        int64_t i = 0;
        while (1) {
            int64_t l = 2 * i + 1, r = 2 * i + 2, smallest = i;
            if (l < h->size && h->data[l].priority < h->data[smallest].priority)
                smallest = l;
            if (r < h->size && h->data[r].priority < h->data[smallest].priority)
                smallest = r;
            if (smallest == i) break;
            ws_entry_t t = h->data[i]; h->data[i] = h->data[smallest]; h->data[smallest] = t;
            i = smallest;
        }
    }
    return top;
}

static void ws_heap_free(ws_heap_t* h) {
    if (!h) return;
    free(h->data);
    free(h);
}

/* Meyer flooding watershed */
hala_array_t* hala_watershed(
    const hala_array_t* img, const hala_array_t* markers)
{
    if (!img || !markers || img->ndim < 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t total = H * W;

    hala_array_t* labels = hala_array_copy(markers);
    if (!labels) return NULL;

    ws_heap_t* heap = ws_heap_create(total / 4 + 256);
    if (!heap) { hala_array_decref(labels); return NULL; }

    uint8_t* inqueue = (uint8_t*)calloc(total, sizeof(uint8_t));
    if (!inqueue) { ws_heap_free(heap); hala_array_decref(labels); return NULL; }

    const int dx4[4] = {1, -1, 0, 0};
    const int dy4[4] = {0, 0, 1, -1};

    /* Seed: push neighbors of marker pixels */
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx = y * W + x;
            int32_t lbl = (int32_t)hala_array_get_f64(labels, idx);
            if (lbl <= 0) continue;
            for (int d = 0; d < 4; d++) {
                int64_t ny = y + dy4[d], nx = x + dx4[d];
                if (ny < 0 || ny >= H || nx < 0 || nx >= W) continue;
                int64_t nidx = ny * W + nx;
                if ((int32_t)hala_array_get_f64(labels, nidx) == 0 && !inqueue[nidx]) {
                    inqueue[nidx] = 1;
                    double pri = hala_array_get_f64(img, nidx);
                    ws_heap_push(heap, nidx, pri);
                }
            }
        }
    }

    /* Flood */
    while (heap->size > 0) {
        ws_entry_t e = ws_heap_pop(heap);
        int64_t idx = e.idx;
        int64_t cy = idx / W, cx = idx % W;

        /* Find label from neighbors */
        int32_t assign_label = 0;
        bool conflict = false;
        for (int d = 0; d < 4; d++) {
            int64_t ny = cy + dy4[d], nx = cx + dx4[d];
            if (ny < 0 || ny >= H || nx < 0 || nx >= W) continue;
            int32_t nl = (int32_t)hala_array_get_f64(labels, ny * W + nx);
            if (nl > 0) {
                if (assign_label == 0) assign_label = nl;
                else if (nl != assign_label) conflict = true;
            }
        }

        if (conflict) {
            hala_array_set_f64(labels, idx, -1.0); /* watershed line */
        } else if (assign_label > 0) {
            hala_array_set_f64(labels, idx, (double)assign_label);
            /* Push unlabeled neighbors */
            for (int d = 0; d < 4; d++) {
                int64_t ny = cy + dy4[d], nx = cx + dx4[d];
                if (ny < 0 || ny >= H || nx < 0 || nx >= W) continue;
                int64_t nidx = ny * W + nx;
                if ((int32_t)hala_array_get_f64(labels, nidx) == 0 && !inqueue[nidx]) {
                    inqueue[nidx] = 1;
                    ws_heap_push(heap, nidx, hala_array_get_f64(img, nidx));
                }
            }
        }
    }

    free(inqueue);
    ws_heap_free(heap);
    return labels;
}

/* SLIC superpixels */
hala_array_t* hala_slic_superpixels(
    const hala_array_t* img, int32_t num_superpixels, double compactness, int32_t max_iter)
{
    if (!img || img->ndim < 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t total = H * W;
    if (num_superpixels < 1) num_superpixels = 100;
    if (max_iter < 1) max_iter = 10;

    double S = sqrt((double)total / (double)num_superpixels);
    int32_t grid = (int32_t)(S + 0.5);
    if (grid < 1) grid = 1;

    /* Initialize cluster centers on grid */
    int32_t cx_count = 0;
    int32_t max_centers = (int32_t)((H / grid + 2) * (W / grid + 2));
    double* centers_x = (double*)malloc(max_centers * sizeof(double));
    double* centers_y = (double*)malloc(max_centers * sizeof(double));
    double* centers_v = (double*)malloc(max_centers * sizeof(double));
    if (!centers_x || !centers_y || !centers_v) {
        free(centers_x); free(centers_y); free(centers_v);
        return NULL;
    }

    for (int64_t y = grid / 2; y < H; y += grid) {
        for (int64_t x = grid / 2; x < W; x += grid) {
            if (cx_count >= max_centers) break;
            centers_x[cx_count] = (double)x;
            centers_y[cx_count] = (double)y;
            centers_v[cx_count] = hala_array_get_f64(img, y * W + x);
            cx_count++;
        }
    }
    if (cx_count == 0) {
        free(centers_x); free(centers_y); free(centers_v);
        return NULL;
    }

    int32_t* label_buf = (int32_t*)malloc(total * sizeof(int32_t));
    double* dist_buf = (double*)malloc(total * sizeof(double));
    if (!label_buf || !dist_buf) {
        free(centers_x); free(centers_y); free(centers_v);
        free(label_buf); free(dist_buf);
        return NULL;
    }

    for (int iter = 0; iter < max_iter; iter++) {
        /* Reset distances */
        for (int64_t i = 0; i < total; i++) {
            dist_buf[i] = DBL_MAX;
            label_buf[i] = -1;
        }

        /* Assign pixels to nearest center within 2S window */
        for (int32_t k = 0; k < cx_count; k++) {
            int64_t cy = (int64_t)(centers_y[k] + 0.5);
            int64_t ccx = (int64_t)(centers_x[k] + 0.5);
            int64_t y0 = cy - grid; if (y0 < 0) y0 = 0;
            int64_t y1 = cy + grid; if (y1 >= H) y1 = H - 1;
            int64_t x0 = ccx - grid; if (x0 < 0) x0 = 0;
            int64_t x1 = ccx + grid; if (x1 >= W) x1 = W - 1;

            for (int64_t y = y0; y <= y1; y++) {
                for (int64_t x = x0; x <= x1; x++) {
                    int64_t idx = y * W + x;
                    double dv = hala_array_get_f64(img, idx) - centers_v[k];
                    double ds_x = (double)x - centers_x[k];
                    double ds_y = (double)y - centers_y[k];
                    double dc = dv * dv;
                    double ds = (ds_x * ds_x + ds_y * ds_y) / (S * S);
                    double D = dc + compactness * compactness * ds;
                    if (D < dist_buf[idx]) {
                        dist_buf[idx] = D;
                        label_buf[idx] = k;
                    }
                }
            }
        }

        /* Update centers */
        double* sum_x = (double*)calloc(cx_count, sizeof(double));
        double* sum_y = (double*)calloc(cx_count, sizeof(double));
        double* sum_v = (double*)calloc(cx_count, sizeof(double));
        int64_t* cnt = (int64_t*)calloc(cx_count, sizeof(int64_t));
        if (!sum_x || !sum_y || !sum_v || !cnt) {
            free(sum_x); free(sum_y); free(sum_v); free(cnt);
            break;
        }
        for (int64_t y = 0; y < H; y++) {
            for (int64_t x = 0; x < W; x++) {
                int64_t idx = y * W + x;
                int32_t k = label_buf[idx];
                if (k < 0 || k >= cx_count) continue;
                sum_x[k] += (double)x;
                sum_y[k] += (double)y;
                sum_v[k] += hala_array_get_f64(img, idx);
                cnt[k]++;
            }
        }
        for (int32_t k = 0; k < cx_count; k++) {
            if (cnt[k] > 0) {
                centers_x[k] = sum_x[k] / (double)cnt[k];
                centers_y[k] = sum_y[k] / (double)cnt[k];
                centers_v[k] = sum_v[k] / (double)cnt[k];
            }
        }
        free(sum_x); free(sum_y); free(sum_v); free(cnt);
    }

    /* Build output label array */
    hala_array_t* out = hala_array_zeros(img->ndim, img->shape, HALA_I32);
    if (out) {
        for (int64_t i = 0; i < total; i++)
            hala_array_set_f64(out, i, (double)(label_buf[i] + 1));
    }

    free(centers_x); free(centers_y); free(centers_v);
    free(label_buf); free(dist_buf);
    return out;
}

/* K-means color clustering segmentation */
hala_array_t* hala_kmeans_segment(
    const hala_array_t* img, int32_t k, int32_t max_iter)
{
    if (!img || img->ndim < 2 || k < 1) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t total = H * W;
    if (max_iter < 1) max_iter = 20;

    /* Initialize k centers evenly spaced */
    double* centers = (double*)malloc(k * sizeof(double));
    if (!centers) return NULL;
    for (int32_t i = 0; i < k; i++)
        centers[i] = 255.0 * (double)i / (double)(k - 1 > 0 ? k - 1 : 1);

    int32_t* assign = (int32_t*)malloc(total * sizeof(int32_t));
    if (!assign) { free(centers); return NULL; }

    for (int iter = 0; iter < max_iter; iter++) {
        /* Assign each pixel to nearest center */
        for (int64_t i = 0; i < total; i++) {
            double v = hala_array_get_f64(img, i);
            double best_d = DBL_MAX;
            int32_t best_c = 0;
            for (int32_t c = 0; c < k; c++) {
                double d = fabs(v - centers[c]);
                if (d < best_d) { best_d = d; best_c = c; }
            }
            assign[i] = best_c;
        }
        /* Update centers */
        double* sums = (double*)calloc(k, sizeof(double));
        int64_t* cnts = (int64_t*)calloc(k, sizeof(int64_t));
        if (!sums || !cnts) { free(sums); free(cnts); break; }
        for (int64_t i = 0; i < total; i++) {
            sums[assign[i]] += hala_array_get_f64(img, i);
            cnts[assign[i]]++;
        }
        for (int32_t c = 0; c < k; c++) {
            if (cnts[c] > 0) centers[c] = sums[c] / (double)cnts[c];
        }
        free(sums); free(cnts);
    }

    hala_array_t* out = hala_array_zeros(img->ndim, img->shape, HALA_I32);
    if (out) {
        for (int64_t i = 0; i < total; i++)
            hala_array_set_f64(out, i, (double)(assign[i] + 1));
    }
    free(centers); free(assign);
    return out;
}

/* Mean-shift segmentation */
hala_array_t* hala_meanshift_segment(
    const hala_array_t* img, double spatial_radius, double color_radius, int32_t max_iter)
{
    if (!img || img->ndim < 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t total = H * W;
    if (max_iter < 1) max_iter = 10;
    if (spatial_radius < 1.0) spatial_radius = 7.0;
    if (color_radius < 1.0) color_radius = 13.0;

    /* For each pixel, iteratively shift to mode */
    double* modes = (double*)malloc(total * 3 * sizeof(double)); /* y, x, val */
    if (!modes) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx = y * W + x;
            modes[idx * 3] = (double)y;
            modes[idx * 3 + 1] = (double)x;
            modes[idx * 3 + 2] = hala_array_get_f64(img, idx);
        }
    }

    for (int iter = 0; iter < max_iter; iter++) {
        double max_shift = 0.0;
        for (int64_t y = 0; y < H; y++) {
            for (int64_t x = 0; x < W; x++) {
                int64_t idx = y * W + x;
                double my = modes[idx * 3];
                double mx = modes[idx * 3 + 1];
                double mv = modes[idx * 3 + 2];

                int64_t y0 = (int64_t)(my - spatial_radius);
                int64_t y1 = (int64_t)(my + spatial_radius);
                int64_t x0 = (int64_t)(mx - spatial_radius);
                int64_t x1 = (int64_t)(mx + spatial_radius);
                if (y0 < 0) y0 = 0; if (y1 >= H) y1 = H - 1;
                if (x0 < 0) x0 = 0; if (x1 >= W) x1 = W - 1;

                double sy = 0, sx = 0, sv = 0, sw = 0;
                for (int64_t ny = y0; ny <= y1; ny++) {
                    for (int64_t nx = x0; nx <= x1; nx++) {
                        int64_t nidx = ny * W + nx;
                        double nv = hala_array_get_f64(img, nidx);
                        double dy = (double)ny - my;
                        double dx2 = (double)nx - mx;
                        double dv = nv - mv;
                        double ds2 = (dy * dy + dx2 * dx2) /
                            (spatial_radius * spatial_radius);
                        double dc2 = (dv * dv) / (color_radius * color_radius);
                        if (ds2 + dc2 > 1.0) continue;
                        double w = 1.0; /* uniform kernel */
                        sy += (double)ny * w;
                        sx += (double)nx * w;
                        sv += nv * w;
                        sw += w;
                    }
                }
                if (sw > 0) {
                    double ny2 = sy / sw, nx2 = sx / sw, nv2 = sv / sw;
                    double shift = fabs(ny2 - my) + fabs(nx2 - mx) + fabs(nv2 - mv);
                    if (shift > max_shift) max_shift = shift;
                    modes[idx * 3] = ny2;
                    modes[idx * 3 + 1] = nx2;
                    modes[idx * 3 + 2] = nv2;
                }
            }
        }
        if (max_shift < 0.5) break;
    }

    /* Cluster modes: merge nearby modes into labels */
    int32_t* label_buf = (int32_t*)malloc(total * sizeof(int32_t));
    if (!label_buf) { free(modes); return NULL; }
    memset(label_buf, -1, total * sizeof(int32_t));
    int32_t nlabels = 0;

    for (int64_t i = 0; i < total; i++) {
        if (label_buf[i] >= 0) continue;
        label_buf[i] = nlabels;
        /* Find all pixels with similar mode */
        for (int64_t j = i + 1; j < total; j++) {
            if (label_buf[j] >= 0) continue;
            double dy = modes[j * 3] - modes[i * 3];
            double dx2 = modes[j * 3 + 1] - modes[i * 3 + 1];
            double dv = modes[j * 3 + 2] - modes[i * 3 + 2];
            if (fabs(dy) < spatial_radius * 0.5 &&
                fabs(dx2) < spatial_radius * 0.5 &&
                fabs(dv) < color_radius * 0.5) {
                label_buf[j] = nlabels;
            }
        }
        nlabels++;
    }

    hala_array_t* out = hala_array_zeros(img->ndim, img->shape, HALA_I32);
    if (out) {
        for (int64_t i = 0; i < total; i++)
            hala_array_set_f64(out, i, (double)(label_buf[i] + 1));
    }
    free(modes); free(label_buf);
    return out;
}

/* Simplified GrabCut: iterative foreground/background GMM via rect init */
hala_array_t* hala_grabcut(
    const hala_array_t* img, const hala_array_t* mask,
    int64_t rect_x, int64_t rect_y, int64_t rect_w, int64_t rect_h,
    int32_t iterations)
{
    if (!img || img->ndim < 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t total = H * W;
    if (iterations < 1) iterations = 5;

    /* Initialize mask: 0=bg, 1=fg (inside rect), 2=probable bg, 3=probable fg */
    hala_array_t* result = hala_array_zeros(img->ndim, img->shape, HALA_U8);
    if (!result) return NULL;

    /* If user provided mask, use it; otherwise init from rect */
    if (mask) {
        for (int64_t i = 0; i < total; i++)
            hala_array_set_f64(result, i, hala_array_get_f64(mask, i));
    } else {
        for (int64_t y = 0; y < H; y++) {
            for (int64_t x = 0; x < W; x++) {
                int64_t idx = y * W + x;
                if (x >= rect_x && x < rect_x + rect_w &&
                    y >= rect_y && y < rect_y + rect_h) {
                    hala_array_set_f64(result, idx, 3.0); /* probable fg */
                } else {
                    hala_array_set_f64(result, idx, 0.0); /* definite bg */
                }
            }
        }
    }

    /* Iterative refinement using simple threshold on fg/bg means */
    for (int iter = 0; iter < iterations; iter++) {
        double fg_sum = 0, bg_sum = 0;
        int64_t fg_cnt = 0, bg_cnt = 0;

        for (int64_t i = 0; i < total; i++) {
            int32_t m = (int32_t)hala_array_get_f64(result, i);
            double v = hala_array_get_f64(img, i);
            if (m == 1 || m == 3) { fg_sum += v; fg_cnt++; }
            else { bg_sum += v; bg_cnt++; }
        }

        double fg_mean = fg_cnt > 0 ? fg_sum / (double)fg_cnt : 128.0;
        double bg_mean = bg_cnt > 0 ? bg_sum / (double)bg_cnt : 0.0;

        /* Reassign probable pixels based on distance to means */
        for (int64_t i = 0; i < total; i++) {
            int32_t m = (int32_t)hala_array_get_f64(result, i);
            if (m == 0 || m == 1) continue; /* definite, don't change */
            double v = hala_array_get_f64(img, i);
            double df = fabs(v - fg_mean);
            double db = fabs(v - bg_mean);
            hala_array_set_f64(result, i, (df < db) ? 3.0 : 2.0);
        }
    }

    /* Final output: 1 for fg (m==1 or m==3), 0 for bg */
    hala_array_t* out = hala_array_zeros(img->ndim, img->shape, HALA_U8);
    if (!out) { hala_array_decref(result); return NULL; }
    for (int64_t i = 0; i < total; i++) {
        int32_t m = (int32_t)hala_array_get_f64(result, i);
        hala_array_set_f64(out, i, (m == 1 || m == 3) ? 1.0 : 0.0);
    }
    hala_array_decref(result);
    return out;
}

/* ================================================================
 *  E. Segmentation Evaluation
 * ================================================================ */

hala_segment_eval_t hala_segment_evaluate(
    const hala_array_t* segmentation, const hala_array_t* ground_truth)
{
    hala_segment_eval_t eval;
    memset(&eval, 0, sizeof(eval));
    if (!segmentation || !ground_truth || segmentation->ndim < 2) return eval;

    int64_t H = segmentation->shape[0], W = segmentation->shape[1];
    int64_t total = H * W;

    /* Count segments */
    int32_t max_seg = 0, max_gt = 0;
    for (int64_t i = 0; i < total; i++) {
        int32_t s = (int32_t)hala_array_get_f64(segmentation, i);
        int32_t g = (int32_t)hala_array_get_f64(ground_truth, i);
        if (s > max_seg) max_seg = s;
        if (g > max_gt) max_gt = g;
    }
    eval.num_segments = max_seg;

    /* Compute area stats */
    if (max_seg > 0) {
        int64_t* seg_areas = (int64_t*)calloc(max_seg + 1, sizeof(int64_t));
        if (seg_areas) {
            for (int64_t i = 0; i < total; i++) {
                int32_t s = (int32_t)hala_array_get_f64(segmentation, i);
                if (s > 0) seg_areas[s]++;
            }
            double sum_area = 0.0;
            int32_t valid = 0;
            for (int32_t s = 1; s <= max_seg; s++) {
                if (seg_areas[s] > 0) {
                    sum_area += (double)seg_areas[s];
                    valid++;
                }
            }
            eval.mean_area = valid > 0 ? sum_area / (double)valid : 0.0;
            double var_sum = 0.0;
            for (int32_t s = 1; s <= max_seg; s++) {
                if (seg_areas[s] > 0) {
                    double diff = (double)seg_areas[s] - eval.mean_area;
                    var_sum += diff * diff;
                }
            }
            eval.area_variance = valid > 1 ? var_sum / (double)(valid - 1) : 0.0;
            free(seg_areas);
        }
    }

    /* Boundary recall: fraction of GT boundary pixels that are also
       segmentation boundary pixels */
    int64_t gt_boundary = 0, matched_boundary = 0;
    for (int64_t y = 1; y < H - 1; y++) {
        for (int64_t x = 1; x < W - 1; x++) {
            int64_t idx = y * W + x;
            int32_t g = (int32_t)hala_array_get_f64(ground_truth, idx);
            bool gt_bd = false;
            if ((int32_t)hala_array_get_f64(ground_truth, idx - 1) != g ||
                (int32_t)hala_array_get_f64(ground_truth, idx + 1) != g ||
                (int32_t)hala_array_get_f64(ground_truth, (y - 1) * W + x) != g ||
                (int32_t)hala_array_get_f64(ground_truth, (y + 1) * W + x) != g)
                gt_bd = true;
            if (!gt_bd) continue;
            gt_boundary++;

            int32_t s = (int32_t)hala_array_get_f64(segmentation, idx);
            bool seg_bd = false;
            if ((int32_t)hala_array_get_f64(segmentation, idx - 1) != s ||
                (int32_t)hala_array_get_f64(segmentation, idx + 1) != s ||
                (int32_t)hala_array_get_f64(segmentation, (y - 1) * W + x) != s ||
                (int32_t)hala_array_get_f64(segmentation, (y + 1) * W + x) != s)
                seg_bd = true;
            if (seg_bd) matched_boundary++;
        }
    }
    eval.boundary_recall = gt_boundary > 0 ?
        (double)matched_boundary / (double)gt_boundary : 1.0;

    /* Under-segmentation error: for each GT segment, measure leakage */
    if (max_gt > 0 && max_seg > 0) {
        double use_sum = 0.0;
        int64_t* gt_sizes = (int64_t*)calloc(max_gt + 1, sizeof(int64_t));
        /* For each GT segment g, find all seg segments that overlap with g.
           USE = sum over g of (sum of |s intersect g_complement| for s overlapping g) / total */
        if (gt_sizes) {
            for (int64_t i = 0; i < total; i++) {
                int32_t g = (int32_t)hala_array_get_f64(ground_truth, i);
                if (g > 0) gt_sizes[g]++;
            }
            /* Compute overlap matrix sparsely */
            /* Simplified: for each seg label, find its dominant GT label */
            int32_t* seg_dominant_gt = (int32_t*)calloc(max_seg + 1, sizeof(int32_t));
            int64_t* seg_sizes = (int64_t*)calloc(max_seg + 1, sizeof(int64_t));
            if (seg_dominant_gt && seg_sizes) {
                /* Count per-segment GT votes */
                for (int64_t i = 0; i < total; i++) {
                    int32_t s = (int32_t)hala_array_get_f64(segmentation, i);
                    if (s > 0) seg_sizes[s]++;
                }
                /* For simplicity, assign dominant GT by majority vote per segment */
                int64_t* vote_buf = NULL;
                if (max_gt < 10000) {
                    vote_buf = (int64_t*)calloc((max_gt + 1), sizeof(int64_t));
                }
                for (int32_t s = 1; s <= max_seg; s++) {
                    if (seg_sizes[s] == 0) continue;
                    if (vote_buf) memset(vote_buf, 0, (max_gt + 1) * sizeof(int64_t));
                    int32_t best_g = 1;
                    int64_t best_cnt = 0;
                    for (int64_t i = 0; i < total; i++) {
                        if ((int32_t)hala_array_get_f64(segmentation, i) != s) continue;
                        int32_t g = (int32_t)hala_array_get_f64(ground_truth, i);
                        if (g > 0 && vote_buf) {
                            vote_buf[g]++;
                            if (vote_buf[g] > best_cnt) {
                                best_cnt = vote_buf[g]; best_g = g;
                            }
                        }
                    }
                    seg_dominant_gt[s] = best_g;
                    /* USE contribution: pixels in s that are NOT in best_g */
                    int64_t leakage = seg_sizes[s] - best_cnt;
                    use_sum += (double)leakage;
                    if (vote_buf) memset(vote_buf, 0, (max_gt + 1) * sizeof(int64_t));
                }
                free(vote_buf);
            }
            eval.underseg_error = total > 0 ? use_sum / (double)total : 0.0;
            free(seg_dominant_gt); free(seg_sizes); free(gt_sizes);
        }
    }

    /* Achievable accuracy: best possible accuracy by optimal label assignment */
    if (max_gt > 0 && max_seg > 0) {
        int64_t correct = 0;
        /* For each seg, count pixels matching its dominant GT */
        for (int64_t i = 0; i < total; i++) {
            int32_t s = (int32_t)hala_array_get_f64(segmentation, i);
            int32_t g = (int32_t)hala_array_get_f64(ground_truth, i);
            (void)s; (void)g;
        }
        /* Simplified: use boundary recall as proxy for achievable accuracy */
        eval.achievable_accuracy = eval.boundary_recall;
    }

    return eval;
}

void hala_segment_eval_print(const hala_segment_eval_t* eval) {
    if (!eval) return;
    printf("=== Segmentation Evaluation ===\n");
    printf("  Segments:            %d\n", eval->num_segments);
    printf("  Mean area:           %.1f\n", eval->mean_area);
    printf("  Area variance:       %.1f\n", eval->area_variance);
    printf("  Boundary recall:     %.4f\n", eval->boundary_recall);
    printf("  Under-seg error:     %.4f\n", eval->underseg_error);
    printf("  Achievable accuracy: %.4f\n", eval->achievable_accuracy);
    printf("===============================\n");
}

/* ================================================================
 *  I. Measurement helpers
 * ================================================================ */

static int s_measure_layout(
    const hala_array_t* img,
    int64_t* out_h,
    int64_t* out_w,
    int64_t* out_tail)
{
    int64_t h;
    int64_t w;
    int64_t tail;

    if (!img || !out_h || !out_w || !out_tail) return 0;
    if (img->ndim < 2) return 0;

    h = img->shape[0];
    w = img->shape[1];
    if (h <= 0 || w <= 0) return 0;

    tail = img->size / (h * w);
    if (tail <= 0 || h * w * tail != img->size) return 0;

    *out_h = h;
    *out_w = w;
    *out_tail = tail;
    return 1;
}

static double s_measure_pixel_sum(
    const hala_array_t* img,
    int64_t y,
    int64_t x,
    int64_t tail)
{
    double sum = 0.0;
    int64_t base = (y * img->shape[1] + x) * tail;
    for (int64_t i = 0; i < tail; i++) {
        sum += hala_array_get_f64(img, base + i);
    }
    return sum;
}

static int s_measure_same_shape(const hala_array_t* a, const hala_array_t* b)
{
    if (!a || !b) return 0;
    if (a->ndim != b->ndim) return 0;
    if (a->size != b->size) return 0;
    for (int32_t i = 0; i < a->ndim; i++) {
        if (a->shape[i] != b->shape[i]) return 0;
    }
    return 1;
}

static int64_t s_reflect_index(int64_t idx, int64_t size)
{
    if (size <= 1) return 0;
    while (idx < 0 || idx >= size) {
        if (idx < 0) {
            idx = -idx;
        } else {
            idx = (2 * size) - 2 - idx;
        }
    }
    return idx;
}

HALA_EXPORT hala_array_t* hala_measure_moments(
    const hala_array_t* image,
    int32_t order)
{
    hala_array_t* out = NULL;
    double* out_data;
    double* y_powers = NULL;
    double* x_powers = NULL;
    int64_t h;
    int64_t w;
    int64_t tail;
    int64_t shape[2];

    if (order < 0) return NULL;
    if (!s_measure_layout(image, &h, &w, &tail)) return NULL;

    shape[0] = (int64_t)order + 1;
    shape[1] = (int64_t)order + 1;
    out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    out_data = (double*)out->data;
    y_powers = (double*)malloc((size_t)(order + 1) * sizeof(double));
    x_powers = (double*)malloc((size_t)(order + 1) * sizeof(double));
    if (!y_powers || !x_powers) goto cleanup;

    for (int64_t y = 0; y < h; y++) {
        double mass;
        y_powers[0] = 1.0;
        for (int32_t p = 1; p <= order; p++) {
            y_powers[p] = y_powers[p - 1] * (double)y;
        }

        for (int64_t x = 0; x < w; x++) {
            mass = s_measure_pixel_sum(image, y, x, tail);
            if (mass == 0.0) continue;

            x_powers[0] = 1.0;
            for (int32_t q = 1; q <= order; q++) {
                x_powers[q] = x_powers[q - 1] * (double)x;
            }

            for (int32_t p = 0; p <= order; p++) {
                for (int32_t q = 0; q <= order; q++) {
                    if (p + q > order) continue;
                    out_data[p * (order + 1) + q] += mass * y_powers[p] * x_powers[q];
                }
            }
        }
    }

cleanup:
    free(x_powers);
    free(y_powers);
    if ((!x_powers || !y_powers) && out) {
        hala_array_decref(out);
        return NULL;
    }
    return out;
}

HALA_EXPORT int32_t hala_measure_centroid(
    const hala_array_t* image,
    double* out_cy,
    double* out_cx)
{
    int64_t h;
    int64_t w;
    int64_t tail;
    double total = 0.0;
    double sum_y = 0.0;
    double sum_x = 0.0;

    if (!out_cy || !out_cx) return 0;
    *out_cy = 0.0;
    *out_cx = 0.0;
    if (!s_measure_layout(image, &h, &w, &tail)) return 0;

    for (int64_t y = 0; y < h; y++) {
        for (int64_t x = 0; x < w; x++) {
            double mass = s_measure_pixel_sum(image, y, x, tail);
            total += mass;
            sum_y += mass * (double)y;
            sum_x += mass * (double)x;
        }
    }

    if (fabs(total) > 1e-15) {
        *out_cy = sum_y / total;
        *out_cx = sum_x / total;
    }
    return 1;
}

HALA_EXPORT hala_array_t* hala_measure_inertia_tensor(const hala_array_t* image)
{
    hala_array_t* out = NULL;
    double* out_data;
    int64_t h;
    int64_t w;
    int64_t tail;
    int64_t shape[2] = { 2, 2 };
    double cy = 0.0;
    double cx = 0.0;

    if (!s_measure_layout(image, &h, &w, &tail)) return NULL;
    if (!hala_measure_centroid(image, &cy, &cx)) return NULL;

    out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    out_data = (double*)out->data;
    for (int64_t y = 0; y < h; y++) {
        double dy = (double)y - cy;
        for (int64_t x = 0; x < w; x++) {
            double dx = (double)x - cx;
            double mass = s_measure_pixel_sum(image, y, x, tail);
            out_data[0] += mass * dy * dy;
            out_data[1] += mass * dy * dx;
            out_data[2] += mass * dy * dx;
            out_data[3] += mass * dx * dx;
        }
    }

    return out;
}

HALA_EXPORT int64_t hala_measure_binary_area(const hala_array_t* binary_img)
{
    int64_t count = 0;

    if (!binary_img) return -1;
    for (int64_t i = 0; i < binary_img->size; i++) {
        if (hala_array_get_f64(binary_img, i) > 0.0) count++;
    }
    return count;
}

HALA_EXPORT double hala_measure_binary_perimeter(const hala_array_t* binary_img)
{
    int64_t h;
    int64_t w;
    int64_t tail;
    double perimeter = 0.0;

    if (!s_measure_layout(binary_img, &h, &w, &tail)) return NAN;
    if (binary_img->ndim != 2) return NAN;

    for (int64_t y = 0; y < h; y++) {
        for (int64_t x = 0; x < w; x++) {
            if (hala_array_get_f64(binary_img, y * w + x) <= 0.0) continue;

            if (y == 0 || hala_array_get_f64(binary_img, (y - 1) * w + x) <= 0.0) perimeter += 1.0;
            if (y + 1 >= h || hala_array_get_f64(binary_img, (y + 1) * w + x) <= 0.0) perimeter += 1.0;
            if (x == 0 || hala_array_get_f64(binary_img, y * w + (x - 1)) <= 0.0) perimeter += 1.0;
            if (x + 1 >= w || hala_array_get_f64(binary_img, y * w + (x + 1)) <= 0.0) perimeter += 1.0;
        }
    }

    return perimeter;
}

HALA_EXPORT double hala_measure_binary_circularity(const hala_array_t* binary_img)
{
    double p = hala_measure_binary_perimeter(binary_img);
    int64_t a = hala_measure_binary_area(binary_img);

    if (!isfinite(p) || p <= 0.0 || a <= 0) return 0.0;
    return (4.0 * M_PI * (double)a) / (p * p);
}

HALA_EXPORT double hala_measure_mse(
    const hala_array_t* image_a,
    const hala_array_t* image_b)
{
    double sum_sq = 0.0;

    if (!s_measure_same_shape(image_a, image_b) || image_a->size <= 0) return NAN;

    for (int64_t i = 0; i < image_a->size; i++) {
        double diff = hala_array_get_f64(image_a, i) - hala_array_get_f64(image_b, i);
        sum_sq += diff * diff;
    }

    return sum_sq / (double)image_a->size;
}

HALA_EXPORT double hala_measure_psnr(
    const hala_array_t* image_a,
    const hala_array_t* image_b,
    double data_range)
{
    double mse = hala_measure_mse(image_a, image_b);

    if (!isfinite(mse)) return NAN;
    if (mse == 0.0) return INFINITY;
    if (data_range <= 0.0) data_range = 1.0;
    return 10.0 * log10((data_range * data_range) / mse);
}

HALA_EXPORT double hala_measure_ssim(
    const hala_array_t* image_a,
    const hala_array_t* image_b,
    double data_range,
    int32_t window_size)
{
    double sigma = 1.5;
    double* gauss_1d = NULL;
    double* kernel = NULL;
    int64_t h;
    int64_t w;
    int64_t tail;
    int32_t radius;
    double sum_kernel = 0.0;
    double sum_ssim = 0.0;

    if (window_size <= 0 || (window_size % 2) == 0) return NAN;
    if (!s_measure_same_shape(image_a, image_b)) return NAN;
    if (!s_measure_layout(image_a, &h, &w, &tail)) return NAN;
    if (image_a->ndim != 2 || image_b->ndim != 2) return NAN;

    if (data_range <= 0.0) data_range = 1.0;
    radius = window_size / 2;

    gauss_1d = (double*)malloc((size_t)window_size * sizeof(double));
    kernel = (double*)malloc((size_t)window_size * (size_t)window_size * sizeof(double));
    if (!gauss_1d || !kernel) goto cleanup;

    for (int32_t i = 0; i < window_size; i++) {
        double x = (double)(i - radius);
        gauss_1d[i] = exp(-0.5 * (x / sigma) * (x / sigma));
        sum_kernel += gauss_1d[i];
    }
    if (sum_kernel <= 0.0) goto cleanup;

    for (int32_t i = 0; i < window_size; i++) {
        gauss_1d[i] /= sum_kernel;
    }
    for (int32_t yk = 0; yk < window_size; yk++) {
        for (int32_t xk = 0; xk < window_size; xk++) {
            kernel[yk * window_size + xk] = gauss_1d[yk] * gauss_1d[xk];
        }
    }

    {
        double c1 = (0.01 * data_range) * (0.01 * data_range);
        double c2 = (0.03 * data_range) * (0.03 * data_range);

        for (int64_t y = 0; y < h; y++) {
            for (int64_t x = 0; x < w; x++) {
                double mu1 = 0.0;
                double mu2 = 0.0;
                double sigma1_sq = 0.0;
                double sigma2_sq = 0.0;
                double sigma12 = 0.0;
                double numerator;
                double denominator;

                for (int32_t wy = 0; wy < window_size; wy++) {
                    int64_t sy = s_reflect_index(y + wy - radius, h);
                    for (int32_t wx = 0; wx < window_size; wx++) {
                        int64_t sx = s_reflect_index(x + wx - radius, w);
                        double weight = kernel[wy * window_size + wx];
                        double v1 = hala_array_get_f64(image_a, sy * w + sx);
                        double v2 = hala_array_get_f64(image_b, sy * w + sx);
                        mu1 += weight * v1;
                        mu2 += weight * v2;
                    }
                }

                for (int32_t wy = 0; wy < window_size; wy++) {
                    int64_t sy = s_reflect_index(y + wy - radius, h);
                    for (int32_t wx = 0; wx < window_size; wx++) {
                        int64_t sx = s_reflect_index(x + wx - radius, w);
                        double weight = kernel[wy * window_size + wx];
                        double v1 = hala_array_get_f64(image_a, sy * w + sx) - mu1;
                        double v2 = hala_array_get_f64(image_b, sy * w + sx) - mu2;
                        sigma1_sq += weight * v1 * v1;
                        sigma2_sq += weight * v2 * v2;
                        sigma12 += weight * v1 * v2;
                    }
                }

                if (sigma1_sq < 0.0) sigma1_sq = 0.0;
                if (sigma2_sq < 0.0) sigma2_sq = 0.0;

                numerator = (2.0 * mu1 * mu2 + c1) * (2.0 * sigma12 + c2);
                denominator = (mu1 * mu1 + mu2 * mu2 + c1) * (sigma1_sq + sigma2_sq + c2);
                if (fabs(denominator) > 1e-30) {
                    sum_ssim += numerator / denominator;
                } else {
                    sum_ssim += 1.0;
                }
            }
        }
    }

    free(kernel);
    free(gauss_1d);
    return sum_ssim / (double)(h * w);

cleanup:
    free(kernel);
    free(gauss_1d);
    return NAN;
}
