/**
 * hala_image_morphology.c -- HaLa C core: Image morphology routines
 *
 * Pure C11, self-contained. Implements erosion, dilation, opening,
 * closing, skeletonization (Zhang-Suen), and hole filling.
 *
 * All images are single-channel uint8_t row-major arrays (w * h).
 * Structuring elements (SE) are uint8_t arrays where nonzero = active.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_algorithms.h"
#include "hala_memory.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ================================================================== */
/*  1. hala_image_morph_erode                                          */
/*     For each pixel, output 0 if any SE-active neighbour is 0,       */
/*     otherwise keep the minimum value under the SE footprint.        */
/* ================================================================== */

void hala_image_morph_erode(const uint8_t *src, uint8_t *dst,
                            int w, int h,
                            const uint8_t *se, int sw, int sh)
{
    if (!src || !dst || !se || w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
        return;

    int cx = sw / 2;
    int cy = sh / 2;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint8_t min_val = 255;
            for (int sy = 0; sy < sh; ++sy) {
                for (int sx = 0; sx < sw; ++sx) {
                    if (!se[sy * sw + sx]) continue;
                    int nx = x + sx - cx;
                    int ny = y + sy - cy;
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                        /* Treat out-of-bounds as background (0) */
                        min_val = 0;
                    } else {
                        uint8_t v = src[ny * w + nx];
                        if (v < min_val) min_val = v;
                    }
                }
            }
            dst[y * w + x] = min_val;
        }
    }
}

/* ================================================================== */
/*  2. hala_image_morph_dilate                                         */
/*     For each pixel, output 255 if any SE-active neighbour is 255,   */
/*     otherwise keep the maximum value under the SE footprint.        */
/* ================================================================== */

void hala_image_morph_dilate(const uint8_t *src, uint8_t *dst,
                             int w, int h,
                             const uint8_t *se, int sw, int sh)
{
    if (!src || !dst || !se || w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
        return;

    int cx = sw / 2;
    int cy = sh / 2;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint8_t max_val = 0;
            for (int sy = 0; sy < sh; ++sy) {
                for (int sx = 0; sx < sw; ++sx) {
                    if (!se[sy * sw + sx]) continue;
                    int nx = x + sx - cx;
                    int ny = y + sy - cy;
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                        /* Out-of-bounds treated as 0 for dilation */
                        continue;
                    }
                    uint8_t v = src[ny * w + nx];
                    if (v > max_val) max_val = v;
                }
            }
            dst[y * w + x] = max_val;
        }
    }
}

/* ================================================================== */
/*  3. hala_image_morph_open  -- erode then dilate                     */
/* ================================================================== */

void hala_image_morph_open(const uint8_t *src, uint8_t *dst,
                           int w, int h,
                           const uint8_t *se, int sw, int sh)
{
    if (!src || !dst || !se || w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
        return;

    size_t n = (size_t)w * h;
    uint8_t *tmp = (uint8_t *)malloc(n);
    if (!tmp) return;

    hala_image_morph_erode(src, tmp, w, h, se, sw, sh);
    hala_image_morph_dilate(tmp, dst, w, h, se, sw, sh);

    free(tmp);
}

/* ================================================================== */
/*  4. hala_image_morph_close -- dilate then erode                     */
/* ================================================================== */

void hala_image_morph_close(const uint8_t *src, uint8_t *dst,
                            int w, int h,
                            const uint8_t *se, int sw, int sh)
{
    if (!src || !dst || !se || w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
        return;

    size_t n = (size_t)w * h;
    uint8_t *tmp = (uint8_t *)malloc(n);
    if (!tmp) return;

    hala_image_morph_dilate(src, tmp, w, h, se, sw, sh);
    hala_image_morph_erode(tmp, dst, w, h, se, sw, sh);

    free(tmp);
}

/* ================================================================== */
/*  5. hala_image_morph_skeleton -- Zhang-Suen thinning algorithm      */
/*                                                                     */
/*  Input: binary image (0 = background, nonzero = foreground).        */
/*  Output: skeleton where foreground pixels are 255, background 0.    */
/*  Iterates two sub-passes until no pixels are removed.               */
/* ================================================================== */

/* Helper: count nonzero 8-neighbours of pixel (x,y) in img */
static int zs_count_neighbours(const uint8_t *img, int w, int h,
                               int x, int y)
{
    int count = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            int nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                if (img[ny * w + nx]) count++;
            }
        }
    }
    return count;
}

/*
 * Count 0->1 transitions in the ordered sequence P2..P9,P2
 * where the 8-neighbours are numbered:
 *
 *   P9 P2 P3
 *   P8 P1 P4
 *   P7 P6 P5
 *
 * P1 is the center pixel at (x,y).
 */
static int zs_transitions(const uint8_t *img, int w, int h,
                           int x, int y)
{
    /* Neighbour offsets in order P2,P3,P4,P5,P6,P7,P8,P9 */
    static const int dx8[8] = { 0,  1,  1,  1,  0, -1, -1, -1};
    static const int dy8[8] = {-1, -1,  0,  1,  1,  1,  0, -1};

    int trans = 0;
    for (int i = 0; i < 8; ++i) {
        int nx1 = x + dx8[i],       ny1 = y + dy8[i];
        int nx2 = x + dx8[(i+1)%8], ny2 = y + dy8[(i+1)%8];

        int v1 = 0, v2 = 0;
        if (nx1 >= 0 && nx1 < w && ny1 >= 0 && ny1 < h)
            v1 = img[ny1 * w + nx1] ? 1 : 0;
        if (nx2 >= 0 && nx2 < w && ny2 >= 0 && ny2 < h)
            v2 = img[ny2 * w + nx2] ? 1 : 0;

        if (v1 == 0 && v2 == 1) trans++;
    }
    return trans;
}

/* Get pixel value with bounds check (0 if out of bounds) */
static inline int zs_px(const uint8_t *img, int w, int h, int x, int y)
{
    if (x < 0 || x >= w || y < 0 || y >= h) return 0;
    return img[y * w + x] ? 1 : 0;
}

void hala_image_morph_skeleton(const uint8_t *src, uint8_t *dst,
                               int w, int h)
{
    if (!src || !dst || w <= 0 || h <= 0) return;

    size_t n = (size_t)w * h;

    /* Binarize into dst: 1 for foreground, 0 for background */
    for (size_t i = 0; i < n; ++i)
        dst[i] = src[i] ? 1 : 0;

    /* Marker array for pixels to delete in each sub-iteration */
    uint8_t *marker = (uint8_t *)calloc(n, 1);
    if (!marker) return;

    int changed = 1;
    while (changed) {
        changed = 0;

        /* --- Sub-iteration 1 --- */
        memset(marker, 0, n);
        for (int y = 1; y < h - 1; ++y) {
            for (int x = 1; x < w - 1; ++x) {
                if (!dst[y * w + x]) continue;

                int B = zs_count_neighbours(dst, w, h, x, y);
                int A = zs_transitions(dst, w, h, x, y);

                /* P2, P4, P6, P8 */
                int P2 = zs_px(dst, w, h, x,     y - 1);
                int P4 = zs_px(dst, w, h, x + 1, y    );
                int P6 = zs_px(dst, w, h, x,     y + 1);
                int P8 = zs_px(dst, w, h, x - 1, y    );

                if (B >= 2 && B <= 6 &&
                    A == 1 &&
                    (P2 * P4 * P6) == 0 &&
                    (P4 * P6 * P8) == 0)
                {
                    marker[y * w + x] = 1;
                }
            }
        }
        for (size_t i = 0; i < n; ++i) {
            if (marker[i]) { dst[i] = 0; changed = 1; }
        }

        /* --- Sub-iteration 2 --- */
        memset(marker, 0, n);
        for (int y = 1; y < h - 1; ++y) {
            for (int x = 1; x < w - 1; ++x) {
                if (!dst[y * w + x]) continue;

                int B = zs_count_neighbours(dst, w, h, x, y);
                int A = zs_transitions(dst, w, h, x, y);

                int P2 = zs_px(dst, w, h, x,     y - 1);
                int P4 = zs_px(dst, w, h, x + 1, y    );
                int P6 = zs_px(dst, w, h, x,     y + 1);
                int P8 = zs_px(dst, w, h, x - 1, y    );

                if (B >= 2 && B <= 6 &&
                    A == 1 &&
                    (P2 * P4 * P8) == 0 &&
                    (P2 * P6 * P8) == 0)
                {
                    marker[y * w + x] = 1;
                }
            }
        }
        for (size_t i = 0; i < n; ++i) {
            if (marker[i]) { dst[i] = 0; changed = 1; }
        }
    }

    free(marker);

    /* Scale back to 0/255 */
    for (size_t i = 0; i < n; ++i)
        dst[i] = dst[i] ? 255 : 0;
}

/* ================================================================== */
/*  6. hala_image_morph_fill_holes                                     */
/*                                                                     */
/*  Algorithm:                                                         */
/*    1. Create a "border-connected background" mask by flood-filling  */
/*       from every border pixel that is background (0).               */
/*    2. Any background pixel NOT reached by the flood fill is a hole. */
/*    3. Output = original OR filled holes.                            */
/* ================================================================== */

void hala_image_morph_fill_holes(const uint8_t *src, uint8_t *dst,
                                 int w, int h)
{
    if (!src || !dst || w <= 0 || h <= 0) return;

    size_t n = (size_t)w * h;

    /* visited[i] = 1 means pixel i is reachable background from border */
    uint8_t *visited = (uint8_t *)calloc(n, 1);
    if (!visited) return;

    /* BFS queue -- worst case every pixel */
    int *queue = (int *)malloc(n * sizeof(int));
    if (!queue) { free(visited); return; }

    int qhead = 0, qtail = 0;

    /* Seed: all border pixels that are background */
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (y == 0 || y == h - 1 || x == 0 || x == w - 1) {
                int idx = y * w + x;
                if (src[idx] == 0 && !visited[idx]) {
                    visited[idx] = 1;
                    queue[qtail++] = idx;
                }
            }
        }
    }

    /* 4-connected BFS */
    static const int dx4[4] = {1, -1, 0,  0};
    static const int dy4[4] = {0,  0, 1, -1};

    while (qhead < qtail) {
        int idx = queue[qhead++];
        int cx = idx % w;
        int cy = idx / w;

        for (int d = 0; d < 4; ++d) {
            int nx = cx + dx4[d];
            int ny = cy + dy4[d];
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
            int nidx = ny * w + nx;
            if (!visited[nidx] && src[nidx] == 0) {
                visited[nidx] = 1;
                queue[qtail++] = nidx;
            }
        }
    }

    /*
     * Build output:
     *   - If original pixel is foreground -> foreground (255)
     *   - If pixel is background but NOT visited -> it's a hole -> fill (255)
     *   - If pixel is background and visited -> stays background (0)
     */
    for (size_t i = 0; i < n; ++i) {
        if (src[i] != 0) {
            dst[i] = src[i];
        } else {
            dst[i] = visited[i] ? 0 : 255;
        }
    }

    free(queue);
    free(visited);
}

/* ================================================================== */
/*  7. hala_image_morph_run_tests -- smoke tests                       */
/* ================================================================== */

/* Internal helper: create a 3x3 cross structuring element */
static void make_cross_3x3(uint8_t se[9])
{
    /*  0 1 0
     *  1 1 1
     *  0 1 0  */
    se[0] = 0; se[1] = 1; se[2] = 0;
    se[3] = 1; se[4] = 1; se[5] = 1;
    se[6] = 0; se[7] = 1; se[8] = 0;
}

/* Internal helper: create a 3x3 square (full) structuring element */
static void make_square_3x3(uint8_t se[9])
{
    for (int i = 0; i < 9; ++i) se[i] = 1;
}

/* Simple assertion macro for tests */
#define MORPH_ASSERT(cond, msg)                                       \
    do {                                                              \
        if (!(cond)) {                                                \
            fprintf(stderr, "  FAIL: %s\n", msg);                     \
            fails++;                                                  \
        } else {                                                      \
            passes++;                                                 \
        }                                                             \
    } while (0)

void hala_image_morph_run_tests(void)
{
    int passes = 0, fails = 0;

    printf("=== hala_image_morph_run_tests ===\n");

    /* ---- Test 1: Erode a 5x5 image with a 3x3 square SE ---- */
    {
        /*  All-white 5x5 image with a single black pixel at (2,2) */
        uint8_t img[25];
        memset(img, 255, 25);
        img[2 * 5 + 2] = 0;

        uint8_t out[25];
        uint8_t se[9];
        make_square_3x3(se);

        hala_image_morph_erode(img, out, 5, 5, se, 3, 3);

        /* After erosion with 3x3 square, the black pixel should spread
         * to its 8-neighbours. Center and all 8 neighbours should be 0. */
        MORPH_ASSERT(out[2 * 5 + 2] == 0, "erode: center pixel is 0");
        MORPH_ASSERT(out[1 * 5 + 2] == 0, "erode: north pixel is 0");
        MORPH_ASSERT(out[3 * 5 + 2] == 0, "erode: south pixel is 0");
        MORPH_ASSERT(out[2 * 5 + 1] == 0, "erode: west pixel is 0");
        MORPH_ASSERT(out[2 * 5 + 3] == 0, "erode: east pixel is 0");
        /* Corner of image should still be 255 */
        MORPH_ASSERT(out[0] == 255, "erode: corner stays white");
    }

    /* ---- Test 2: Dilate a 5x5 image with a 3x3 cross SE ---- */
    {
        /* All-black 5x5 image with a single white pixel at (2,2) */
        uint8_t img[25];
        memset(img, 0, 25);
        img[2 * 5 + 2] = 255;

        uint8_t out[25];
        uint8_t se[9];
        make_cross_3x3(se);

        hala_image_morph_dilate(img, out, 5, 5, se, 3, 3);

        /* After dilation with cross SE, the white pixel spreads to
         * its 4-connected neighbours. */
        MORPH_ASSERT(out[2 * 5 + 2] == 255, "dilate: center is 255");
        MORPH_ASSERT(out[1 * 5 + 2] == 255, "dilate: north is 255");
        MORPH_ASSERT(out[3 * 5 + 2] == 255, "dilate: south is 255");
        MORPH_ASSERT(out[2 * 5 + 1] == 255, "dilate: west is 255");
        MORPH_ASSERT(out[2 * 5 + 3] == 255, "dilate: east is 255");
        /* Diagonal should remain 0 with cross SE */
        MORPH_ASSERT(out[1 * 5 + 1] == 0, "dilate: NW diagonal stays 0");
        MORPH_ASSERT(out[0] == 0, "dilate: corner stays 0");
    }

    /* ---- Test 3: Open removes small bright spot ---- */
    {
        /* 7x7 black image with a single white pixel at (3,3) */
        uint8_t img[49];
        memset(img, 0, 49);
        img[3 * 7 + 3] = 255;

        uint8_t out[49];
        uint8_t se[9];
        make_square_3x3(se);

        hala_image_morph_open(img, out, 7, 7, se, 3, 3);

        /* Opening should remove the isolated pixel */
        MORPH_ASSERT(out[3 * 7 + 3] == 0, "open: isolated pixel removed");
    }

    /* ---- Test 4: Close fills small dark spot ---- */
    {
        /* 7x7 white image with a single black pixel at (3,3) */
        uint8_t img[49];
        memset(img, 255, 49);
        img[3 * 7 + 3] = 0;

        uint8_t out[49];
        uint8_t se[9];
        make_square_3x3(se);

        hala_image_morph_close(img, out, 7, 7, se, 3, 3);

        /* Closing should fill the isolated dark pixel */
        MORPH_ASSERT(out[3 * 7 + 3] == 255, "close: isolated hole filled");
    }

    /* ---- Test 5: Skeleton of a thick horizontal bar ---- */
    {
        /* 9x9 image with a 7-wide, 3-tall horizontal bar centered */
        uint8_t img[81];
        memset(img, 0, 81);
        for (int y = 3; y <= 5; ++y)
            for (int x = 1; x <= 7; ++x)
                img[y * 9 + x] = 255;

        uint8_t out[81];
        hala_image_morph_skeleton(img, out, 9, 9);

        /* The skeleton should be non-empty and thinner than original */
        int orig_count = 0, skel_count = 0;
        for (int i = 0; i < 81; ++i) {
            if (img[i]) orig_count++;
            if (out[i]) skel_count++;
        }
        MORPH_ASSERT(skel_count > 0, "skeleton: result is non-empty");
        MORPH_ASSERT(skel_count < orig_count,
                     "skeleton: thinner than original");
        /* Middle row should have skeleton pixels */
        int mid_row_has_skel = 0;
        for (int x = 0; x < 9; ++x) {
            if (out[4 * 9 + x]) { mid_row_has_skel = 1; break; }
        }
        MORPH_ASSERT(mid_row_has_skel, "skeleton: middle row has pixels");
    }

    /* ---- Test 6: Fill holes ---- */
    {
        /*
         * 7x7 image: a white border rectangle with a black interior
         * (the interior black region is a "hole").
         *
         *  1 1 1 1 1 1 1
         *  1 0 0 0 0 0 1
         *  1 0 0 0 0 0 1
         *  1 0 0 0 0 0 1
         *  1 0 0 0 0 0 1
         *  1 0 0 0 0 0 1
         *  1 1 1 1 1 1 1
         */
        uint8_t img[49];
        memset(img, 0, 49);
        for (int y = 0; y < 7; ++y)
            for (int x = 0; x < 7; ++x)
                if (y == 0 || y == 6 || x == 0 || x == 6)
                    img[y * 7 + x] = 255;

        uint8_t out[49];
        hala_image_morph_fill_holes(img, out, 7, 7);

        /* After filling, interior should be 255 */
        MORPH_ASSERT(out[3 * 7 + 3] == 255, "fill_holes: center filled");
        MORPH_ASSERT(out[1 * 7 + 1] == 255, "fill_holes: inner corner filled");
        /* Border foreground should remain */
        MORPH_ASSERT(out[0] == 255, "fill_holes: border preserved");
    }

    /* ---- Test 7: Fill holes with no holes (all background) ---- */
    {
        uint8_t img[25];
        memset(img, 0, 25);
        uint8_t out[25];
        hala_image_morph_fill_holes(img, out, 5, 5);

        int any_filled = 0;
        for (int i = 0; i < 25; ++i)
            if (out[i]) { any_filled = 1; break; }
        MORPH_ASSERT(!any_filled, "fill_holes: no holes in empty image");
    }

    /* ---- Test 8: Erode with cross SE on all-white image ---- */
    {
        uint8_t img[25];
        memset(img, 255, 25);
        uint8_t out[25];
        uint8_t se[9];
        make_cross_3x3(se);

        hala_image_morph_erode(img, out, 5, 5, se, 3, 3);

        /* Interior pixels should remain 255 */
        MORPH_ASSERT(out[2 * 5 + 2] == 255,
                     "erode all-white: interior stays 255");
        /* Border pixels: cross SE reaches out of bounds -> 0 */
        MORPH_ASSERT(out[0 * 5 + 0] == 0,
                     "erode all-white: corner eroded to 0");
    }

    /* ---- Test 9: Dilate idempotent on all-white ---- */
    {
        uint8_t img[25];
        memset(img, 255, 25);
        uint8_t out[25];
        uint8_t se[9];
        make_square_3x3(se);

        hala_image_morph_dilate(img, out, 5, 5, se, 3, 3);

        int all_white = 1;
        for (int i = 0; i < 25; ++i)
            if (out[i] != 255) { all_white = 0; break; }
        MORPH_ASSERT(all_white, "dilate all-white: stays all-white");
    }

    /* ---- Test 10: Skeleton of single pixel ---- */
    {
        uint8_t img[25];
        memset(img, 0, 25);
        img[2 * 5 + 2] = 255;

        uint8_t out[25];
        hala_image_morph_skeleton(img, out, 5, 5);

        /* A single pixel should survive thinning (it has no neighbours
         * to thin against, but it's on the border of the 1-pixel region
         * so Zhang-Suen may or may not keep it depending on B count).
         * We just check the result is reasonable: at most 1 pixel. */
        int count = 0;
        for (int i = 0; i < 25; ++i)
            if (out[i]) count++;
        MORPH_ASSERT(count <= 1, "skeleton single pixel: at most 1 pixel");
    }

    /* ---- Summary ---- */
    printf("  Morphology tests: %d passed, %d failed\n", passes, fails);
    if (fails == 0)
        printf("  All morphology tests PASSED.\n");
}
