/**
 * hala_image_segmentation.c -- HaLa C core: Image Segmentation
 *
 * Pure C11, self-contained. Implements classical image segmentation algorithms.
 * Images are represented as flat row-major arrays of double [0,1].
 *
 * Copyright (c) HaLa Project
 */

#include "hala_algorithms.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  Internal helpers                                                   */
/* ================================================================== */

static inline int seg_min(int a, int b) { return a < b ? a : b; }
static inline int seg_max(int a, int b) { return a > b ? a : b; }
static inline double seg_clamp(double x, double lo, double hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

/* Union-Find */
static int uf_find(int *p, int x) {
    while (p[x] != x) { p[x] = p[p[x]]; x = p[x]; }
    return x;
}
static void uf_union(int *p, int *rank_arr, int a, int b) {
    a = uf_find(p, a); b = uf_find(p, b);
    if (a == b) return;
    if (rank_arr[a] < rank_arr[b]) { int t = a; a = b; b = t; }
    p[b] = a;
    if (rank_arr[a] == rank_arr[b]) rank_arr[a]++;
}

/* Simple min-heap for watershed */
typedef struct { int idx; double val; } HeapNode;
typedef struct { HeapNode *data; int size, cap; } MinHeap;

static void heap_init(MinHeap *h, int cap) {
    h->data = (HeapNode *)malloc(cap * sizeof(HeapNode));
    h->size = 0; h->cap = cap;
}
static void heap_push(MinHeap *h, int idx, double val) {
    if (h->size >= h->cap) {
        h->cap *= 2;
        h->data = (HeapNode *)realloc(h->data, h->cap * sizeof(HeapNode));
    }
    int i = h->size++;
    h->data[i].idx = idx; h->data[i].val = val;
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (h->data[parent].val <= h->data[i].val) break;
        HeapNode tmp = h->data[i];
        h->data[i] = h->data[parent];
        h->data[parent] = tmp;
        i = parent;
    }
}
static HeapNode heap_pop(MinHeap *h) {
    HeapNode top = h->data[0];
    h->data[0] = h->data[--h->size];
    int i = 0;
    for (;;) {
        int l = 2 * i + 1, r = 2 * i + 2, smallest = i;
        if (l < h->size && h->data[l].val < h->data[smallest].val) smallest = l;
        if (r < h->size && h->data[r].val < h->data[smallest].val) smallest = r;
        if (smallest == i) break;
        HeapNode tmp = h->data[i];
        h->data[i] = h->data[smallest];
        h->data[smallest] = tmp;
        i = smallest;
    }
    return top;
}
static void heap_free(MinHeap *h) { free(h->data); }

static const int dy4[4] = {-1, 1, 0, 0};
static const int dx4[4] = { 0, 0,-1, 1};
static const int dy8[8] = {-1,-1,-1, 0, 0, 1, 1, 1};
static const int dx8[8] = {-1, 0, 1,-1, 1,-1, 0, 1};

/* ================================================================== */
/*  1. Otsu threshold                                                  */
/* ================================================================== */

double hala_image_seg_otsu(const double *img, int w, int h) {
    int n = w * h;
    int hist[256];
    memset(hist, 0, sizeof(hist));
    for (int i = 0; i < n; i++) {
        int bin = (int)(seg_clamp(img[i], 0.0, 1.0) * 255.0);
        if (bin > 255) bin = 255;
        hist[bin]++;
    }
    double sum = 0.0;
    for (int i = 0; i < 256; i++) sum += (double)i * hist[i];
    double sumB = 0.0;
    int wB = 0;
    double maxVar = 0.0;
    int bestT = 0;
    for (int t = 0; t < 256; t++) {
        wB += hist[t];
        if (wB == 0) continue;
        int wF = n - wB;
        if (wF == 0) break;
        sumB += (double)t * hist[t];
        double mB = sumB / wB;
        double mF = (sum - sumB) / wF;
        double var = (double)wB * (double)wF * (mB - mF) * (mB - mF);
        if (var > maxVar) { maxVar = var; bestT = t; }
    }
    return (double)bestT / 255.0;
}

/* ================================================================== */
/*  2. Adaptive threshold (local mean via integral image)              */
/* ================================================================== */

void hala_image_seg_adaptive_threshold(const double *img, uint8_t *out,
                                       int w, int h, int block, double c) {
    int half = block / 2;
    if (half < 1) half = 1;
    double *integ = (double *)calloc((size_t)(h + 1) * (w + 1), sizeof(double));
    if (!integ) return;
    for (int r = 1; r <= h; r++) {
        double rs = 0.0;
        for (int col = 1; col <= w; col++) {
            rs += img[(r - 1) * w + (col - 1)];
            integ[r * (w + 1) + col] = rs + integ[(r - 1) * (w + 1) + col];
        }
    }
    for (int r = 0; r < h; r++) {
        for (int col = 0; col < w; col++) {
            int r0 = seg_max(0, r - half);
            int r1 = seg_min(h - 1, r + half);
            int c0 = seg_max(0, col - half);
            int c1 = seg_min(w - 1, col + half);
            int cnt = (r1 - r0 + 1) * (c1 - c0 + 1);
            double s = integ[(r1 + 1) * (w + 1) + (c1 + 1)]
                     - integ[r0 * (w + 1) + (c1 + 1)]
                     - integ[(r1 + 1) * (w + 1) + c0]
                     + integ[r0 * (w + 1) + c0];
            double lm = s / cnt;
            out[r * w + col] = (img[r * w + col] > lm - c) ? 255 : 0;
        }
    }
    free(integ);
}

/* ================================================================== */
/*  3. Watershed (gradient immersion from local minima seeds)          */
/* ================================================================== */

void hala_image_seg_watershed(const double *img, int *labels, int w, int h) {
    int n = w * h;
    double *grad = (double *)malloc(n * sizeof(double));
    if (!grad) return;
    for (int r = 0; r < h; r++) {
        for (int col = 0; col < w; col++) {
            double gx = 0.0, gy = 0.0;
            double v = img[r * w + col];
            if (col + 1 < w) gx = img[r * w + col + 1] - v;
            if (r + 1 < h) gy = img[(r + 1) * w + col] - v;
            grad[r * w + col] = sqrt(gx * gx + gy * gy);
        }
    }
    int label_count = 0;
    for (int i = 0; i < n; i++) labels[i] = 0;
    MinHeap heap;
    heap_init(&heap, n / 4 + 16);
    for (int r = 0; r < h; r++) {
        for (int col = 0; col < w; col++) {
            int idx = r * w + col;
            double v = grad[idx];
            int is_min = 1;
            for (int d = 0; d < 4; d++) {
                int nr = r + dy4[d], nc = col + dx4[d];
                if (nr >= 0 && nr < h && nc >= 0 && nc < w) {
                    if (grad[nr * w + nc] < v) { is_min = 0; break; }
                }
            }
            if (is_min) {
                labels[idx] = ++label_count;
                heap_push(&heap, idx, grad[idx]);
            }
        }
    }
    while (heap.size > 0) {
        HeapNode node = heap_pop(&heap);
        int idx = node.idx;
        int r = idx / w, col = idx % w;
        for (int d = 0; d < 4; d++) {
            int nr = r + dy4[d], nc = col + dx4[d];
            if (nr < 0 || nr >= h || nc < 0 || nc >= w) continue;
            int ni = nr * w + nc;
            if (labels[ni] == 0) {
                labels[ni] = labels[idx];
                heap_push(&heap, ni, grad[ni]);
            }
        }
    }
    heap_free(&heap);
    free(grad);
}

/* ================================================================== */
/*  4. K-Means clustering (grayscale)                                  */
/* ================================================================== */

void hala_image_seg_kmeans(const double *img, int *labels, int w, int h,
                           int k, int max_iter) {
    int n = w * h;
    if (k < 1) k = 1;
    if (k > n) k = n;
    double *centers = (double *)malloc(k * sizeof(double));
    if (!centers) return;
    for (int i = 0; i < k; i++)
        centers[i] = (i + 0.5) / k;
    for (int iter = 0; iter < max_iter; iter++) {
        for (int i = 0; i < n; i++) {
            double best_d = 1e30;
            int best_c = 0;
            for (int c = 0; c < k; c++) {
                double d = fabs(img[i] - centers[c]);
                if (d < best_d) { best_d = d; best_c = c; }
            }
            labels[i] = best_c;
        }
        double *sums = (double *)calloc(k, sizeof(double));
        int *counts = (int *)calloc(k, sizeof(int));
        if (!sums || !counts) { free(sums); free(counts); break; }
        for (int i = 0; i < n; i++) {
            sums[labels[i]] += img[i];
            counts[labels[i]]++;
        }
        int converged = 1;
        for (int c = 0; c < k; c++) {
            if (counts[c] > 0) {
                double nc = sums[c] / counts[c];
                if (fabs(nc - centers[c]) > 1e-8) converged = 0;
                centers[c] = nc;
            }
        }
        free(sums);
        free(counts);
        if (converged) break;
    }
    free(centers);
}

/* ================================================================== */
/*  5. Mean-Shift segmentation                                         */
/* ================================================================== */

void hala_image_seg_meanshift(const double *img, int *labels, int w, int h,
                              double spatial_r, double color_r) {
    int n = w * h;
    double *modes = (double *)malloc(n * 3 * sizeof(double));
    if (!modes) return;
    for (int r = 0; r < h; r++) {
        for (int c = 0; c < w; c++) {
            int i = r * w + c;
            modes[i * 3 + 0] = (double)r;
            modes[i * 3 + 1] = (double)c;
            modes[i * 3 + 2] = img[i];
        }
    }
    double sr2 = spatial_r * spatial_r;
    double cr2 = color_r * color_r;
    for (int iter = 0; iter < 10; iter++) {
        double max_shift = 0.0;
        for (int i = 0; i < n; i++) {
            double my = modes[i * 3 + 0];
            double mx = modes[i * 3 + 1];
            double mv = modes[i * 3 + 2];
            double sy = 0, sx = 0, sv = 0, sw = 0;
            int ry0 = seg_max(0, (int)(my - spatial_r));
            int ry1 = seg_min(h - 1, (int)(my + spatial_r));
            int rx0 = seg_max(0, (int)(mx - spatial_r));
            int rx1 = seg_min(w - 1, (int)(mx + spatial_r));
            for (int r = ry0; r <= ry1; r++) {
                for (int c = rx0; c <= rx1; c++) {
                    int j = r * w + c;
                    double ddy = modes[j * 3 + 0] - my;
                    double ddx = modes[j * 3 + 1] - mx;
                    double dv = modes[j * 3 + 2] - mv;
                    if (ddy * ddy + ddx * ddx <= sr2 && dv * dv <= cr2) {
                        sy += modes[j * 3 + 0];
                        sx += modes[j * 3 + 1];
                        sv += modes[j * 3 + 2];
                        sw += 1.0;
                    }
                }
            }
            if (sw > 0) {
                double ny = sy / sw, nx = sx / sw, nv = sv / sw;
                double shift = (ny - my) * (ny - my) + (nx - mx) * (nx - mx)
                             + (nv - mv) * (nv - mv);
                if (shift > max_shift) max_shift = shift;
                modes[i * 3 + 0] = ny;
                modes[i * 3 + 1] = nx;
                modes[i * 3 + 2] = nv;
            }
        }
        if (max_shift < 0.1) break;
    }
    for (int i = 0; i < n; i++) labels[i] = -1;
    int nlabels = 0;
    for (int i = 0; i < n; i++) {
        if (labels[i] >= 0) continue;
        labels[i] = nlabels;
        for (int j = i + 1; j < n; j++) {
            if (labels[j] >= 0) continue;
            double ddy = modes[i * 3 + 0] - modes[j * 3 + 0];
            double ddx = modes[i * 3 + 1] - modes[j * 3 + 1];
            double dv = modes[i * 3 + 2] - modes[j * 3 + 2];
            if (ddy * ddy + ddx * ddx <= sr2 && dv * dv <= cr2)
                labels[j] = nlabels;
        }
        nlabels++;
    }
    free(modes);
}

/* ================================================================== */
/*  6. SLIC superpixels                                                */
/* ================================================================== */

void hala_image_seg_slic(const double *img, int *labels, int w, int h,
                         int n_segments, double compactness) {
    int n = w * h;
    if (n_segments < 1) n_segments = 1;
    double S = sqrt((double)n / n_segments);
    int step = (int)S;
    if (step < 1) step = 1;
    int max_centers = (h / step + 2) * (w / step + 2);
    double *cy = (double *)malloc(max_centers * sizeof(double));
    double *cx = (double *)malloc(max_centers * sizeof(double));
    double *cv = (double *)malloc(max_centers * sizeof(double));
    double *dist = (double *)malloc(n * sizeof(double));
    if (!cy || !cx || !cv || !dist) {
        free(cy); free(cx); free(cv); free(dist); return;
    }
    int nk = 0;
    for (int r = step / 2; r < h; r += step) {
        for (int c = step / 2; c < w; c += step) {
            cy[nk] = r; cx[nk] = c; cv[nk] = img[r * w + c];
            nk++;
        }
    }
    if (nk == 0) {
        nk = 1; cy[0] = h / 2.0; cx[0] = w / 2.0;
        cv[0] = img[(h / 2) * w + w / 2];
    }
    for (int i = 0; i < n; i++) { labels[i] = -1; dist[i] = 1e30; }
    double m2 = compactness * compactness;
    for (int iter = 0; iter < 10; iter++) {
        for (int ki = 0; ki < nk; ki++) {
            int r0 = seg_max(0, (int)(cy[ki] - 2 * S));
            int r1 = seg_min(h - 1, (int)(cy[ki] + 2 * S));
            int c0 = seg_max(0, (int)(cx[ki] - 2 * S));
            int c1 = seg_min(w - 1, (int)(cx[ki] + 2 * S));
            for (int r = r0; r <= r1; r++) {
                for (int c = c0; c <= c1; c++) {
                    int idx = r * w + c;
                    double ds = (r - cy[ki]) * (r - cy[ki])
                              + (c - cx[ki]) * (c - cx[ki]);
                    double dc = (img[idx] - cv[ki]) * (img[idx] - cv[ki]);
                    double D = dc + m2 * ds / (S * S);
                    if (D < dist[idx]) { dist[idx] = D; labels[idx] = ki; }
                }
            }
        }
        double *sy = (double *)calloc(nk, sizeof(double));
        double *sx = (double *)calloc(nk, sizeof(double));
        double *sv = (double *)calloc(nk, sizeof(double));
        int *sc = (int *)calloc(nk, sizeof(int));
        if (!sy || !sx || !sv || !sc) {
            free(sy); free(sx); free(sv); free(sc); break;
        }
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                int idx = r * w + c;
                int l = labels[idx];
                if (l >= 0 && l < nk) {
                    sy[l] += r; sx[l] += c; sv[l] += img[idx]; sc[l]++;
                }
            }
        }
        for (int ki = 0; ki < nk; ki++) {
            if (sc[ki] > 0) {
                cy[ki] = sy[ki] / sc[ki];
                cx[ki] = sx[ki] / sc[ki];
                cv[ki] = sv[ki] / sc[ki];
            }
        }
        free(sy); free(sx); free(sv); free(sc);
        for (int i = 0; i < n; i++) dist[i] = 1e30;
    }
    for (int i = 0; i < n; i++)
        if (labels[i] < 0) labels[i] = 0;
    free(cy); free(cx); free(cv); free(dist);
}

/* ================================================================== */
/*  7. Connected components (4 or 8 connectivity)                      */
/* ================================================================== */

void hala_image_seg_connected_components(const uint8_t *binary, int *labels,
                                         int w, int h, int connectivity) {
    int n = w * h;
    int *parent = (int *)malloc(n * sizeof(int));
    int *rnk = (int *)calloc(n, sizeof(int));
    if (!parent || !rnk) { free(parent); free(rnk); return; }
    for (int i = 0; i < n; i++) { parent[i] = i; labels[i] = 0; }
    int nconn = (connectivity == 8) ? 8 : 4;
    const int *ddy = (connectivity == 8) ? dy8 : dy4;
    const int *ddx = (connectivity == 8) ? dx8 : dx4;
    for (int r = 0; r < h; r++) {
        for (int c = 0; c < w; c++) {
            int idx = r * w + c;
            if (!binary[idx]) continue;
            for (int d = 0; d < nconn; d++) {
                int nr = r + ddy[d], nc = c + ddx[d];
                if (nr < 0 || nr >= h || nc < 0 || nc >= w) continue;
                if (nr > r || (nr == r && nc > c)) continue;
                int ni = nr * w + nc;
                if (binary[ni]) uf_union(parent, rnk, idx, ni);
            }
        }
    }
    int nlabels = 0;
    int *lmap = (int *)calloc(n, sizeof(int));
    if (!lmap) { free(parent); free(rnk); return; }
    for (int i = 0; i < n; i++) {
        if (!binary[i]) { labels[i] = 0; continue; }
        int root = uf_find(parent, i);
        if (lmap[root] == 0) lmap[root] = ++nlabels;
        labels[i] = lmap[root];
    }
    free(parent); free(rnk); free(lmap);
}

/* ================================================================== */
/*  8. Chan-Vese active contour (level-set)                            */
/* ================================================================== */

void hala_image_seg_chan_vese(const double *img, double *phi, int w, int h,
                              int iters, double mu, double lambda1,
                              double lambda2) {
    int n = w * h;
    double ccx = w / 2.0, ccy = h / 2.0;
    double rad = seg_min(w, h) / 4.0;
    for (int r = 0; r < h; r++) {
        for (int c = 0; c < w; c++) {
            double ddx = c - ccx, ddy = r - ccy;
            phi[r * w + c] = rad - sqrt(ddx * ddx + ddy * ddy);
        }
    }
    double dt = 0.1;
    for (int it = 0; it < iters; it++) {
        double s1 = 0, s2 = 0;
        int n1 = 0, n2 = 0;
        for (int i = 0; i < n; i++) {
            if (phi[i] >= 0) { s1 += img[i]; n1++; }
            else { s2 += img[i]; n2++; }
        }
        double c1 = (n1 > 0) ? s1 / n1 : 0.0;
        double c2 = (n2 > 0) ? s2 / n2 : 0.0;
        for (int r = 1; r < h - 1; r++) {
            for (int c = 1; c < w - 1; c++) {
                int idx = r * w + c;
                double p = phi[idx];
                double lap = phi[idx - 1] + phi[idx + 1]
                           + phi[idx - w] + phi[idx + w] - 4.0 * p;
                double eps = 1.0;
                double delta = eps / (M_PI * (eps * eps + p * p));
                double f1 = (img[idx] - c1); f1 = f1 * f1;
                double f2 = (img[idx] - c2); f2 = f2 * f2;
                phi[idx] += dt * delta * (mu * lap - lambda1 * f1 + lambda2 * f2);
            }
        }
    }
}

/* ================================================================== */
/*  9. Tests                                                           */
/* ================================================================== */

void hala_image_seg_run_tests(void) {
    printf("  [image_seg] Running tests...\n");
    int w = 8, h = 8;

    /* Test 1: Otsu on bimodal image */
    {
        double img[64];
        for (int i = 0; i < 32; i++) img[i] = 0.2;
        for (int i = 32; i < 64; i++) img[i] = 0.8;
        double t = hala_image_seg_otsu(img, w, h);
        assert(t > 0.3 && t < 0.7);
        printf("    [PASS] Otsu threshold = %.3f\n", t);
    }

    /* Test 2: Connected components - two separate blobs */
    {
        uint8_t bin[64];
        int labels[64];
        memset(bin, 0, sizeof(bin));
        bin[0] = 1; bin[1] = 1; bin[8] = 1; bin[9] = 1;
        bin[6] = 1; bin[7] = 1; bin[14] = 1; bin[15] = 1;
        hala_image_seg_connected_components(bin, labels, w, h, 4);
        assert(labels[0] > 0);
        assert(labels[6] > 0);
        assert(labels[0] != labels[6]);
        printf("    [PASS] Connected components: 2 blobs distinguished\n");
    }

    /* Test 3: K-Means on bimodal image */
    {
        double img[64];
        int labels[64];
        for (int i = 0; i < 32; i++) img[i] = 0.1;
        for (int i = 32; i < 64; i++) img[i] = 0.9;
        hala_image_seg_kmeans(img, labels, w, h, 2, 20);
        int dark_label = labels[0];
        int bright_label = labels[32];
        assert(dark_label != bright_label);
        int ok = 1;
        for (int i = 0; i < 32; i++)
            if (labels[i] != dark_label) ok = 0;
        for (int i = 32; i < 64; i++)
            if (labels[i] != bright_label) ok = 0;
        assert(ok);
        printf("    [PASS] K-Means correctly separated bimodal image\n");
    }

    /* Test 4: Adaptive threshold produces valid output */
    {
        double img[64];
        uint8_t out[64];
        for (int i = 0; i < 64; i++) img[i] = (i < 32) ? 0.2 : 0.8;
        hala_image_seg_adaptive_threshold(img, out, w, h, 3, 0.0);
        assert(out[0] == 0 || out[0] == 255);
        printf("    [PASS] Adaptive threshold produced valid output\n");
    }

    printf("  [image_seg] All tests passed.\n");
}
