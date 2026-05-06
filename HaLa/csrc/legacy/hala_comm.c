/******************************************************************************
 * hala_comm.c - HaLa Communications Module
 *
 * Complete digital communications algorithms in pure C11.
 * No external dependencies beyond math.h, stdlib.h, string.h, stdint.h.
 * Naming convention: hala_comm_*
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_COMM_MAX_CONSTRAINT 10
#define HALA_COMM_GF_PRIMITIVE 0x11D

/* ============================================================
 *  Internal PRNG (xorshift64)
 * ============================================================ */
static unsigned long long hala_comm_rng = 0xDEADBEEFCAFE1234ULL;

void hala_comm_srand(unsigned long long seed) {
    hala_comm_rng = seed ? seed : 0xDEADBEEFCAFE1234ULL;
}

static unsigned long long hala_comm_xorshift64(void) {
    unsigned long long x = hala_comm_rng;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    hala_comm_rng = x;
    return x;
}

static double hala_comm_rand_uniform(void) {
    return (hala_comm_xorshift64() >> 11) * (1.0 / 9007199254740992.0);
}

static double hala_comm_rand_gauss(void) {
    double u1 = hala_comm_rand_uniform();
    double u2 = hala_comm_rand_uniform();
    if (u1 < 1e-15) u1 = 1e-15;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* ============================================================
 *  SECTION 1: UTILITY FUNCTIONS
 * ============================================================ */

static double hala_comm_erfc(double x) {
    double a1 = 0.254829592, a2 = -0.284496736, a3 = 1.421413741;
    double a4 = -1.453152027, a5 = 1.061405429, p = 0.3275911;
    double sign = (x >= 0) ? 1.0 : -1.0;
    double xa = fabs(x);
    double t = 1.0 / (1.0 + p * xa);
    double y = 1.0 - (((((a5*t+a4)*t)+a3)*t+a2)*t+a1)*t*exp(-xa*xa);
    return 1.0 - sign * y;
}

double hala_comm_qfunc(double x) {
    return 0.5 * hala_comm_erfc(x / sqrt(2.0));
}

double hala_comm_qfunc_inv(double p) {
    if (p <= 0.0) return 1e30;
    if (p >= 0.5) return 0.0;
    double x = 1.0;
    for (int i = 0; i < 50; i++) {
        double qx = hala_comm_qfunc(x);
        double dq = -exp(-x*x/2.0) / sqrt(2.0*M_PI);
        if (fabs(dq) < 1e-30) break;
        x -= (qx - p) / dq;
    }
    return x;
}

static int hala_comm_gray_enc(int n) { return n ^ (n >> 1); }
static int hala_comm_gray_dec(int g) {
    int n = 0; for (; g; g >>= 1) n ^= g; return n;
}

static int hala_comm_log2i(int M) {
    int k = 0, m = M; while (m > 1) { m >>= 1; k++; } return k;
}

static double hala_comm_sinc(double x) {
    if (fabs(x) < 1e-15) return 1.0;
    double px = M_PI * x;
    return sin(px) / px;
}

static void hala_comm_cmul(double ar, double ai, double br, double bi,
                            double *cr, double *ci) {
    *cr = ar*br - ai*bi;
    *ci = ar*bi + ai*br;
}

/* ============================================================
 *  SECTION 2: CRC
 * ============================================================ */

unsigned char hala_comm_crc8(const unsigned char *data, int len) {
    unsigned char crc = 0xFF;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x80) ? ((crc << 1) ^ 0x07) : (crc << 1);
    }
    return crc;
}

unsigned short hala_comm_crc16(const unsigned char *data, int len) {
    unsigned short crc = 0xFFFF;
    for (int i = 0; i < len; i++) {
        crc ^= (unsigned short)data[i] << 8;
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1);
    }
    return crc;
}

unsigned int hala_comm_crc32(const unsigned char *data, int len) {
    unsigned int crc = 0xFFFFFFFF;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320) : (crc >> 1);
    }
    return ~crc;
}

void hala_comm_crc_generate(const int *data, int dlen,
                             const int *poly, int plen, int *output) {
    int crc_len = plen - 1;
    int total = dlen + crc_len;
    int *pad = (int *)calloc(total, sizeof(int));
    if (!pad) return;
    memcpy(pad, data, dlen * sizeof(int));
    for (int i = 0; i < dlen; i++) {
        if (pad[i]) { for (int j = 0; j < plen; j++) pad[i+j] ^= poly[j]; }
    }
    memcpy(output, data, dlen * sizeof(int));
    memcpy(output + dlen, pad + dlen, crc_len * sizeof(int));
    free(pad);
}

int hala_comm_crc_check(const int *data, int dlen,
                         const int *poly, int plen) {
    int *rem = (int *)calloc(dlen, sizeof(int));
    if (!rem) return 0;
    memcpy(rem, data, dlen * sizeof(int));
    for (int i = 0; i < dlen - plen + 1; i++) {
        if (rem[i]) { for (int j = 0; j < plen; j++) rem[i+j] ^= poly[j]; }
    }
    int sum = 0;
    for (int i = 0; i < dlen; i++) sum += rem[i];
    free(rem);
    return (sum == 0);
}

/* ============================================================
 *  SECTION 3: HAMMING CODE
 * ============================================================ */

static void hala_comm_hamming_H(int r, int *H) {
    int n = (1 << r) - 1;
    for (int j = 1; j <= n; j++)
        for (int i = 0; i < r; i++)
            H[i*n + (j-1)] = (j >> i) & 1;
}

void hala_comm_hamming_encode(const int *data, int *codeword, int r) {
    int n = (1 << r) - 1, k = n - r;
    int *H = (int *)calloc(r * n, sizeof(int));
    if (!H) return;
    hala_comm_hamming_H(r, H);
    for (int i = 0; i < k; i++) codeword[i] = data[i];
    for (int i = 0; i < r; i++) {
        int p = 0;
        for (int j = 0; j < k; j++) p ^= (data[j] & H[i*n+j]);
        codeword[k+i] = p;
    }
    free(H);
}

void hala_comm_hamming_decode(const int *received, int *decoded, int r) {
    int n = (1 << r) - 1, k = n - r;
    int *H = (int *)calloc(r * n, sizeof(int));
    if (!H) return;
    hala_comm_hamming_H(r, H);
    int syn = 0;
    for (int i = 0; i < r; i++) {
        int s = 0;
        for (int j = 0; j < n; j++) s ^= (H[i*n+j] & received[j]);
        syn += s * (1 << i);
    }
    int *corr = (int *)malloc(n * sizeof(int));
    if (!corr) { free(H); return; }
    memcpy(corr, received, n * sizeof(int));
    if (syn > 0 && syn <= n) corr[syn-1] ^= 1;
    memcpy(decoded, corr, k * sizeof(int));
    free(H); free(corr);
}

/* ============================================================
 *  SECTION 4: CONVOLUTIONAL CODE + VITERBI
 * ============================================================ */

static void hala_comm_oct2bin(int oct_val, int length, int *out) {
    int dec = 0, base = 1, tmp = oct_val;
    while (tmp > 0) { dec += (tmp % 10) * base; tmp /= 10; base *= 8; }
    for (int i = 0; i < length; i++)
        out[i] = (dec >> (length-1-i)) & 1;
}

static void hala_comm_build_trellis(int n_states, const int *gen,
                                     int n_gen, int K,
                                     int *next_st, int *out_tbl) {
    int m = K - 1;
    int gb[HALA_COMM_MAX_CONSTRAINT];
    for (int state = 0; state < n_states; state++) {
        int sb[HALA_COMM_MAX_CONSTRAINT];
        for (int i = 0; i < m; i++) sb[i] = (state >> i) & 1;
        for (int ib = 0; ib < 2; ib++) {
            int ns = (ib << (m-1)) | (state >> 1);
            next_st[state*2+ib] = ns;
            int reg[HALA_COMM_MAX_CONSTRAINT];
            reg[0] = ib;
            for (int i = 0; i < m; i++) reg[i+1] = sb[i];
            for (int g = 0; g < n_gen; g++) {
                hala_comm_oct2bin(gen[g], K, gb);
                int o = 0;
                for (int j = 0; j < K; j++) o ^= (reg[j] & gb[j]);
                out_tbl[(state*2+ib)*n_gen+g] = o;
            }
        }
    }
}

void hala_comm_conv_encode(const int *input, int *output, int n,
                            int K, const int *gen, int n_gen) {
    int *reg = (int *)calloc(K, sizeof(int));
    int gb[HALA_COMM_MAX_CONSTRAINT];
    if (!reg) return;
    int oi = 0;
    for (int i = 0; i < n; i++) {
        for (int j = K-1; j > 0; j--) reg[j] = reg[j-1];
        reg[0] = input[i];
        for (int g = 0; g < n_gen; g++) {
            hala_comm_oct2bin(gen[g], K, gb);
            int o = 0;
            for (int j = 0; j < K; j++) o ^= (reg[j] & gb[j]);
            output[oi++] = o;
        }
    }
    free(reg);
}

void hala_comm_viterbi_decode(const double *rx, int *decoded, int n_bits,
                               int K, const int *gen, int n_gen, int soft) {
    int m = K - 1, n_states = 1 << m;
    int *next_st = (int *)calloc(n_states*2, sizeof(int));
    int *out_tbl = (int *)calloc(n_states*2*n_gen, sizeof(int));
    double *pm = (double *)malloc(n_states * sizeof(double));
    double *pm2 = (double *)malloc(n_states * sizeof(double));
    int *surv = (int *)calloc((n_bits+1)*n_states, sizeof(int));
    int *dec = (int *)calloc((n_bits+1)*n_states, sizeof(int));
    if (!next_st||!out_tbl||!pm||!pm2||!surv||!dec) goto cleanup;
    hala_comm_build_trellis(n_states, gen, n_gen, K, next_st, out_tbl);
    for (int s = 0; s < n_states; s++) pm[s] = 1e30;
    pm[0] = 0.0;
    for (int t = 0; t < n_bits; t++) {
        for (int s = 0; s < n_states; s++) pm2[s] = 1e30;
        for (int s = 0; s < n_states; s++) {
            if (pm[s] >= 1e29) continue;
            for (int ib = 0; ib < 2; ib++) {
                int ns = next_st[s*2+ib];
                double bm = 0.0;
                for (int g = 0; g < n_gen; g++) {
                    int exp_b = out_tbl[(s*2+ib)*n_gen+g];
                    if (soft) {
                        double ev = 1.0 - 2.0*exp_b;
                        double d = rx[t*n_gen+g] - ev;
                        bm += d*d;
                    } else {
                        bm += ((int)rx[t*n_gen+g] != exp_b) ? 1.0 : 0.0;
                    }
                }
                double tot = pm[s] + bm;
                if (tot < pm2[ns]) {
                    pm2[ns] = tot;
                    surv[(t+1)*n_states+ns] = s;
                    dec[(t+1)*n_states+ns] = ib;
                }
            }
        }
        memcpy(pm, pm2, n_states*sizeof(double));
    }
    { int st = 0;
      for (int s = 1; s < n_states; s++) if (pm[s] < pm[st]) st = s;
      for (int t = n_bits-1; t >= 0; t--) {
          decoded[t] = dec[(t+1)*n_states+st];
          st = surv[(t+1)*n_states+st];
      }
    }
cleanup:
    free(next_st); free(out_tbl); free(pm); free(pm2);
    free(surv); free(dec);
}

void hala_comm_conv_encode_default(const int *in, int *out, int n) {
    int gen[] = {7, 5};
    hala_comm_conv_encode(in, out, n, 3, gen, 2);
}

void hala_comm_viterbi_decode_default(const int *rx, int *dec, int n) {
    int gen[] = {7, 5};
    double *rxd = (double *)malloc(n*2*sizeof(double));
    if (!rxd) return;
    for (int i = 0; i < n*2; i++) rxd[i] = (double)rx[i];
    hala_comm_viterbi_decode(rxd, dec, n, 3, gen, 2, 0);
    free(rxd);
}

/* ============================================================
 *  SECTION 5: REED-SOLOMON CODE (GF(2^8))
 * ============================================================ */

static int hala_comm_gf_add(int a, int b) { return a ^ b; }

static int hala_comm_gf_mul(int a, int b) {
    int result = 0;
    while (b) {
        if (b & 1) result ^= a;
        a <<= 1;
        if (a & 0x100) a ^= HALA_COMM_GF_PRIMITIVE;
        b >>= 1;
    }
    return result;
}

static int hala_comm_gf_pow(int base, int exp) {
    int r = 1;
    for (int i = 0; i < exp; i++) r = hala_comm_gf_mul(r, base);
    return r;
}

static int hala_comm_gf_inv(int a) {
    if (a == 0) return 0;
    return hala_comm_gf_pow(a, 254);
}

static void hala_comm_rs_gen_poly(int n_parity, int *g, int *g_len) {
    g[0] = 1; *g_len = 1;
    for (int i = 0; i < n_parity; i++) {
        int root = hala_comm_gf_pow(2, i);
        int new_len = *g_len + 1;
        int *ng = (int *)calloc(new_len, sizeof(int));
        if (!ng) return;
        for (int j = 0; j < *g_len; j++) {
            ng[j] = hala_comm_gf_add(ng[j], g[j]);
            ng[j+1] = hala_comm_gf_add(ng[j+1], hala_comm_gf_mul(g[j], root));
        }
        memcpy(g, ng, new_len * sizeof(int));
        *g_len = new_len;
        free(ng);
    }
}

void hala_comm_rs_encode(const int *data, int *codeword, int n, int k) {
    int parity_len = n - k;
    int g[256]; int g_len;
    hala_comm_rs_gen_poly(parity_len, g, &g_len);
    int *rem = (int *)calloc(n, sizeof(int));
    if (!rem) return;
    memcpy(rem, data, k * sizeof(int));
    for (int i = 0; i < k; i++) {
        int coef = rem[i];
        if (coef != 0) {
            for (int j = 0; j < g_len; j++)
                rem[i+j] = hala_comm_gf_add(rem[i+j], hala_comm_gf_mul(coef, g[j]));
        }
    }
    memcpy(codeword, data, k * sizeof(int));
    memcpy(codeword + k, rem + k, parity_len * sizeof(int));
    free(rem);
}

void hala_comm_rs_decode(const int *codeword, int *decoded, int n, int k) {
    int t = (n - k) / 2;
    int *syn = (int *)calloc(2*t, sizeof(int));
    if (!syn) { memcpy(decoded, codeword, k*sizeof(int)); return; }
    int has_err = 0;
    for (int i = 0; i < 2*t; i++) {
        int s = 0, alpha_i = hala_comm_gf_pow(2, i+1), pw = 1;
        for (int j = 0; j < n; j++) {
            s = hala_comm_gf_add(s, hala_comm_gf_mul(codeword[j], pw));
            pw = hala_comm_gf_mul(pw, alpha_i);
        }
        syn[i] = s;
        if (s != 0) has_err = 1;
    }
    if (!has_err) { memcpy(decoded, codeword, k*sizeof(int)); free(syn); return; }
    /* Single-symbol error correction */
    if (syn[0] != 0 && t >= 1 && syn[1] != 0) {
        int err_loc = hala_comm_gf_mul(syn[1], hala_comm_gf_inv(syn[0]));
        int *corr = (int *)malloc(n * sizeof(int));
        if (corr) {
            memcpy(corr, codeword, n * sizeof(int));
            int alpha = hala_comm_gf_pow(2, 1), pw = 1;
            for (int j = 0; j < n; j++) {
                if (pw == err_loc) {
                    corr[j] = hala_comm_gf_add(corr[j], syn[0]);
                    break;
                }
                pw = hala_comm_gf_mul(pw, alpha);
            }
            memcpy(decoded, corr, k * sizeof(int));
            free(corr); free(syn); return;
        }
    }
    memcpy(decoded, codeword, k * sizeof(int));
    free(syn);
}

/* ============================================================
 *  SECTION 6: BCH CODE
 * ============================================================ */

static int hala_comm_bch_m(int n) {
    int m = 1; while ((1 << m) - 1 < n) m++; return m;
}

static int hala_comm_gf2m_mul(int a, int b, int prim, int m) {
    int r = 0;
    while (b) {
        if (b & 1) r ^= a;
        a <<= 1;
        if (a & (1 << m)) a ^= prim;
        b >>= 1;
    }
    return r;
}

static int hala_comm_gf2m_pow(int base, int exp, int m) {
    int prims[] = {0,0,0,0xB,0x13,0x25,0x43,0x89,0x11D};
    int prim = (m <= 8) ? prims[m] : ((1<<m)|3);
    int r = 1, b = base, e = exp;
    while (e > 0) {
        if (e & 1) r = hala_comm_gf2m_mul(r, b, prim, m);
        b = hala_comm_gf2m_mul(b, b, prim, m);
        e >>= 1;
    }
    return r;
}

void hala_comm_bch_encode(const int *data, int *codeword, int n, int k) {
    /* Use known generator polynomials for standard BCH codes */
    int r = n - k;
    int *g = (int *)calloc(r+1, sizeof(int));
    if (!g) return;
    /* Default: simple generator poly */
    g[0] = 1; g[r] = 1;
    if (r > 1) g[1] = 1;
    /* Known BCH generator polys */
    if (n == 7 && k == 4) {
        int gk[] = {1,0,1,1}; memcpy(g, gk, 4*sizeof(int));
    } else if (n == 15 && k == 7) {
        int gk[] = {1,1,1,0,1,0,0,0,1}; memcpy(g, gk, 9*sizeof(int));
    } else if (n == 15 && k == 11) {
        int gk[] = {1,0,0,1,1}; memcpy(g, gk, 5*sizeof(int));
    } else if (n == 15 && k == 5) {
        int gk[] = {1,0,1,0,0,1,1,0,1,1,1}; memcpy(g, gk, 11*sizeof(int));
    } else if (n == 31 && k == 21) {
        int gk[] = {1,0,0,1,0,1,0,0,1,1,1}; memcpy(g, gk, 11*sizeof(int));
    }
    /* Systematic encoding */
    int *pad = (int *)calloc(n, sizeof(int));
    if (!pad) { free(g); return; }
    memcpy(pad, data, k * sizeof(int));
    for (int i = 0; i < k; i++) {
        if (pad[i]) {
            for (int j = 0; j <= r; j++)
                if (i+j < n) pad[i+j] ^= g[j];
        }
    }
    memcpy(codeword, data, k * sizeof(int));
    for (int i = 0; i < r; i++) codeword[k+i] = pad[k+i];
    free(g); free(pad);
}

void hala_comm_bch_decode(const int *codeword, int *decoded, int n, int k) {
    int m = hala_comm_bch_m(n);
    int t = (n - k) / m;
    if (t < 1) t = 1;
    int *syn = (int *)calloc(2*t, sizeof(int));
    if (!syn) { memcpy(decoded, codeword, k*sizeof(int)); return; }
    int has_err = 0;
    for (int i = 0; i < 2*t; i++) {
        int s = 0;
        for (int j = 0; j < n; j++) {
            if (codeword[j])
                s ^= hala_comm_gf2m_pow(2, (j*(i+1)) % ((1<<m)-1), m);
        }
        syn[i] = s;
        if (s) has_err = 1;
    }
    if (!has_err) { memcpy(decoded, codeword, k*sizeof(int)); free(syn); return; }
    /* Single-bit correction */
    int *corr = (int *)malloc(n * sizeof(int));
    if (!corr) { memcpy(decoded, codeword, k*sizeof(int)); free(syn); return; }
    memcpy(corr, codeword, n * sizeof(int));
    if (syn[0] != 0) {
        for (int j = 0; j < n; j++) {
            if (hala_comm_gf2m_pow(2, j, m) == syn[0]) {
                corr[j] ^= 1; break;
            }
        }
    }
    memcpy(decoded, corr, k * sizeof(int));
    free(corr); free(syn);
}

/* ============================================================
 *  SECTION 7: TURBO CODE
 * ============================================================ */

void hala_comm_turbo_encode(const int *data, int *output, int n,
                             const int *interleaver) {
    int gen[] = {7, 5};
    int K = 3, n_gen = 2;
    /* Encoder 1 */
    int *enc1 = (int *)calloc(n * n_gen, sizeof(int));
    if (!enc1) return;
    hala_comm_conv_encode(data, enc1, n, K, gen, n_gen);
    /* Interleave data */
    int *data_int = (int *)malloc(n * sizeof(int));
    if (!data_int) { free(enc1); return; }
    for (int i = 0; i < n; i++) data_int[i] = data[interleaver[i]];
    /* Encoder 2 */
    int *enc2 = (int *)calloc(n * n_gen, sizeof(int));
    if (!enc2) { free(enc1); free(data_int); return; }
    hala_comm_conv_encode(data_int, enc2, n, K, gen, n_gen);
    /* Output: [sys, par1, par2] interleaved per bit */
    for (int i = 0; i < n; i++) {
        output[3*i]   = data[i];
        output[3*i+1] = enc1[2*i+1];
        output[3*i+2] = enc2[2*i+1];
    }
    free(enc1); free(data_int); free(enc2);
}

/* Simplified SOVA decoder returning LLR */
static void hala_comm_sova_decode(const double *rx, int n_sym,
                                   int K, const int *gen, int n_gen,
                                   double *llr) {
    int m = K - 1, n_states = 1 << m;
    int *next_st = (int *)calloc(n_states*2, sizeof(int));
    int *out_tbl = (int *)calloc(n_states*2*n_gen, sizeof(int));
    double *pm = (double *)malloc(n_states * sizeof(double));
    int *surv = (int *)calloc((n_sym+1)*n_states, sizeof(int));
    int *dec = (int *)calloc((n_sym+1)*n_states, sizeof(int));
    if (!next_st||!out_tbl||!pm||!surv||!dec) goto sova_end;
    hala_comm_build_trellis(n_states, gen, n_gen, K, next_st, out_tbl);
    for (int s = 0; s < n_states; s++) pm[s] = -1e30;
    pm[0] = 0.0;
    for (int t = 0; t < n_sym; t++) {
        double *pm2 = (double *)malloc(n_states * sizeof(double));
        if (!pm2) goto sova_end;
        for (int s = 0; s < n_states; s++) pm2[s] = -1e30;
        for (int s = 0; s < n_states; s++) {
            if (pm[s] <= -1e29) continue;
            for (int ib = 0; ib < 2; ib++) {
                int ns = next_st[s*2+ib];
                double exp_out[8];
                for (int g = 0; g < n_gen; g++)
                    exp_out[g] = 1.0 - 2.0 * out_tbl[(s*2+ib)*n_gen+g];
                double bm = 0.0;
                for (int g = 0; g < n_gen; g++)
                    bm += rx[t*n_gen+g] * exp_out[g];
                double tot = pm[s] + bm;
                if (tot > pm2[ns]) {
                    pm2[ns] = tot;
                    surv[(t+1)*n_states+ns] = s;
                    dec[(t+1)*n_states+ns] = ib;
                }
            }
        }
        memcpy(pm, pm2, n_states*sizeof(double));
        free(pm2);
    }
    { int st = 0;
      for (int s = 1; s < n_states; s++) if (pm[s] > pm[st]) st = s;
      for (int t = n_sym-1; t >= 0; t--) {
          llr[t] = 1.0 - 2.0 * dec[(t+1)*n_states+st];
          st = surv[(t+1)*n_states+st];
      }
    }
sova_end:
    free(next_st); free(out_tbl); free(pm); free(surv); free(dec);
}

void hala_comm_turbo_decode(const double *rx, int *decoded, int n,
                             const int *interleaver, int n_iter) {
    int gen[] = {7, 5};
    int K = 3, n_gen = 2;
    /* Separate systematic, parity1, parity2 */
    double *sys = (double *)malloc(n * sizeof(double));
    double *par1 = (double *)malloc(n * sizeof(double));
    double *par2 = (double *)malloc(n * sizeof(double));
    double *ext = (double *)calloc(n, sizeof(double));
    int *deint = (int *)malloc(n * sizeof(int));
    if (!sys||!par1||!par2||!ext||!deint) goto turbo_end;
    for (int i = 0; i < n; i++) {
        sys[i] = rx[3*i]; par1[i] = rx[3*i+1]; par2[i] = rx[3*i+2];
    }
    for (int i = 0; i < n; i++) deint[interleaver[i]] = i;
    for (int iter = 0; iter < n_iter; iter++) {
        /* Decoder 1 */
        double *in1 = (double *)malloc(2*n*sizeof(double));
        double *llr1 = (double *)malloc(n*sizeof(double));
        if (!in1||!llr1) { free(in1); free(llr1); goto turbo_end; }
        for (int i = 0; i < n; i++) {
            in1[2*i] = sys[i] + ext[i];
            in1[2*i+1] = par1[i];
        }
        hala_comm_sova_decode(in1, n, K, gen, n_gen, llr1);
        double *ext1 = (double *)malloc(n*sizeof(double));
        if (!ext1) { free(in1); free(llr1); goto turbo_end; }
        for (int i = 0; i < n; i++) ext1[i] = llr1[i] - sys[i] - ext[i];
        free(in1); free(llr1);
        /* Interleave for decoder 2 */
        double *ext1_int = (double *)malloc(n*sizeof(double));
        double *sys_int = (double *)malloc(n*sizeof(double));
        if (!ext1_int||!sys_int) { free(ext1); free(ext1_int); free(sys_int); goto turbo_end; }
        for (int i = 0; i < n; i++) {
            ext1_int[i] = ext1[interleaver[i]];
            sys_int[i] = sys[interleaver[i]];
        }
        /* Decoder 2 */
        double *in2 = (double *)malloc(2*n*sizeof(double));
        double *llr2 = (double *)malloc(n*sizeof(double));
        if (!in2||!llr2) { free(ext1); free(ext1_int); free(sys_int); free(in2); free(llr2); goto turbo_end; }
        for (int i = 0; i < n; i++) {
            in2[2*i] = sys_int[i] + ext1_int[i];
            in2[2*i+1] = par2[i];
        }
        hala_comm_sova_decode(in2, n, K, gen, n_gen, llr2);
        double *ext2 = (double *)malloc(n*sizeof(double));
        if (!ext2) { free(ext1); free(ext1_int); free(sys_int); free(in2); free(llr2); goto turbo_end; }
        for (int i = 0; i < n; i++)
            ext2[i] = llr2[i] - sys_int[i] - ext1_int[i];
        /* Deinterleave */
        for (int i = 0; i < n; i++) ext[deint[i]] = ext2[i];
        free(ext1); free(ext1_int); free(sys_int); free(in2); free(llr2); free(ext2);
    }
    for (int i = 0; i < n; i++)
        decoded[i] = (sys[i] + ext[i] < 0) ? 1 : 0;
turbo_end:
    free(sys); free(par1); free(par2); free(ext); free(deint);
}

/* ============================================================
 *  SECTION 8: LDPC CODE (Belief Propagation)
 * ============================================================ */

void hala_comm_ldpc_make_matrix(int n, double rate, int col_weight, int *H) {
    int m = (int)(n * (1.0 - rate));
    memset(H, 0, m * n * sizeof(int));
    for (int j = 0; j < n; j++) {
        int cw = (col_weight < m) ? col_weight : m;
        for (int c = 0; c < cw; c++) {
            int row = (int)(hala_comm_rand_uniform() * m);
            if (row >= m) row = m - 1;
            H[row * n + j] = 1;
        }
    }
}

void hala_comm_ldpc_encode(const int *data, int *codeword,
                            const int *H, int m, int n) {
    int k = n - m;
    memcpy(codeword, data, k * sizeof(int));
    for (int i = 0; i < m; i++) {
        int p = 0;
        for (int j = 0; j < k; j++)
            if (H[i*n+j]) p ^= data[j];
        codeword[k+i] = p;
    }
}

void hala_comm_ldpc_decode(const double *llr_in, int *decoded,
                            const int *H, int m, int n, int max_iter) {
    double *L_ch = (double *)malloc(n * sizeof(double));
    double *L_vc = (double *)calloc(m * n, sizeof(double));
    double *L_cv = (double *)calloc(m * n, sizeof(double));
    double *L_total = (double *)malloc(n * sizeof(double));
    if (!L_ch||!L_vc||!L_cv||!L_total) goto ldpc_end;
    memcpy(L_ch, llr_in, n * sizeof(double));
    /* Initialize variable-to-check messages */
    for (int i = 0; i < m; i++)
        for (int j = 0; j < n; j++)
            if (H[i*n+j]) L_vc[i*n+j] = L_ch[j];
    for (int iter = 0; iter < max_iter; iter++) {
        /* Check node update */
        for (int i = 0; i < m; i++) {
            for (int j = 0; j < n; j++) {
                if (!H[i*n+j]) continue;
                double prod = 1.0;
                for (int jj = 0; jj < n; jj++) {
                    if (jj == j || !H[i*n+jj]) continue;
                    double v = tanh(L_vc[i*n+jj] / 2.0);
                    if (v > 0.9999) v = 0.9999;
                    if (v < -0.9999) v = -0.9999;
                    prod *= v;
                }
                if (prod > 0.9999) prod = 0.9999;
                if (prod < -0.9999) prod = -0.9999;
                L_cv[i*n+j] = 2.0 * atanh(prod);
            }
        }
        /* Variable node update */
        for (int j = 0; j < n; j++) {
            L_total[j] = L_ch[j];
            for (int i = 0; i < m; i++)
                if (H[i*n+j]) L_total[j] += L_cv[i*n+j];
        }
        for (int i = 0; i < m; i++)
            for (int j = 0; j < n; j++)
                if (H[i*n+j]) L_vc[i*n+j] = L_total[j] - L_cv[i*n+j];
        /* Hard decision + syndrome check */
        int syn_ok = 1;
        for (int j = 0; j < n; j++) decoded[j] = (L_total[j] < 0) ? 1 : 0;
        for (int i = 0; i < m; i++) {
            int s = 0;
            for (int j = 0; j < n; j++) if (H[i*n+j]) s ^= decoded[j];
            if (s) { syn_ok = 0; break; }
        }
        if (syn_ok) goto ldpc_end;
    }
    for (int j = 0; j < n; j++) decoded[j] = (L_total[j] < 0) ? 1 : 0;
ldpc_end:
    free(L_ch); free(L_vc); free(L_cv); free(L_total);
}

/* ============================================================
 *  SECTION 9: POLAR CODE (Successive Cancellation)
 * ============================================================ */

static void hala_comm_polar_frozen_bits(int N, int K, double design_snr,
                                         int *frozen, int *n_frozen) {
    int n = hala_comm_log2i(N);
    double snr = pow(10.0, design_snr / 10.0);
    double z = exp(-snr);
    /* Bhattacharyya parameter evolution */
    int ch_len = 1;
    double *ch = (double *)malloc(N * sizeof(double));
    if (!ch) return;
    ch[0] = z;
    for (int i = 0; i < n; i++) {
        int new_len = 2 * ch_len;
        double *nc = (double *)malloc(new_len * sizeof(double));
        if (!nc) { free(ch); return; }
        for (int j = 0; j < ch_len; j++) {
            double c = ch[j];
            nc[2*j] = 2*c - c*c;       /* bad channel */
            nc[2*j+1] = c*c;            /* good channel */
        }
        free(ch);
        ch = nc;
        ch_len = new_len;
        for (int j = 0; j < ch_len; j++) {
            if (ch[j] < 0) ch[j] = 0;
            if (ch[j] > 1) ch[j] = 1;
        }
    }
    /* Sort by reliability (worst = highest Bhattacharyya) */
    int *idx = (int *)malloc(N * sizeof(int));
    if (!idx) { free(ch); return; }
    for (int i = 0; i < N; i++) idx[i] = i;
    /* Simple selection sort for frozen bit selection */
    for (int i = 0; i < N - K; i++) {
        int max_j = i;
        for (int j = i + 1; j < N; j++)
            if (ch[idx[j]] > ch[idx[max_j]]) max_j = j;
        int tmp = idx[i]; idx[i] = idx[max_j]; idx[max_j] = tmp;
    }
    *n_frozen = N - K;
    for (int i = 0; i < N - K; i++) frozen[i] = idx[i];
    /* Sort frozen indices */
    for (int i = 0; i < *n_frozen - 1; i++)
        for (int j = i + 1; j < *n_frozen; j++)
            if (frozen[i] > frozen[j]) { int t = frozen[i]; frozen[i] = frozen[j]; frozen[j] = t; }
    free(ch); free(idx);
}

void hala_comm_polar_encode(const int *data, int *codeword, int N, int K,
                             const int *frozen_bits, int n_frozen) {
    int n = hala_comm_log2i(N);
    int *frozen_set = (int *)calloc(N, sizeof(int));
    if (!frozen_set) return;
    int *fb = NULL;
    int nf = n_frozen;
    if (!frozen_bits || n_frozen <= 0) {
        fb = (int *)malloc(N * sizeof(int));
        if (!fb) { free(frozen_set); return; }
        hala_comm_polar_frozen_bits(N, K, 0.0, fb, &nf);
        frozen_bits = fb;
    }
    for (int i = 0; i < nf; i++) frozen_set[frozen_bits[i]] = 1;
    /* Build input vector u */
    int *u = (int *)calloc(N, sizeof(int));
    if (!u) { free(frozen_set); free(fb); return; }
    int di = 0;
    for (int i = 0; i < N; i++) {
        if (!frozen_set[i] && di < K) u[i] = data[di++];
    }
    /* Encode: butterfly */
    memcpy(codeword, u, N * sizeof(int));
    for (int i = 0; i < n; i++) {
        int step = 1 << (i + 1);
        int half = step >> 1;
        for (int j = 0; j < N; j += step)
            for (int k = 0; k < half; k++)
                codeword[j+k] = (codeword[j+k] + codeword[j+k+half]) % 2;
    }
    free(frozen_set); free(u); free(fb);
}

void hala_comm_polar_decode(const double *llr, int *decoded, int N, int K,
                             const int *frozen_bits, int n_frozen) {
    int n = hala_comm_log2i(N);
    int *frozen_set = (int *)calloc(N, sizeof(int));
    if (!frozen_set) return;
    int *fb = NULL;
    int nf = n_frozen;
    if (!frozen_bits || n_frozen <= 0) {
        fb = (int *)malloc(N * sizeof(int));
        if (!fb) { free(frozen_set); return; }
        hala_comm_polar_frozen_bits(N, K, 0.0, fb, &nf);
        frozen_bits = fb;
    }
    for (int i = 0; i < nf; i++) frozen_set[frozen_bits[i]] = 1;
    /* SC decode using LLR array */
    double *L = (double *)calloc((n+1) * N, sizeof(double));
    int *u_hat = (int *)calloc(N, sizeof(int));
    if (!L || !u_hat) { free(frozen_set); free(fb); free(L); free(u_hat); return; }
    memcpy(L + n*N, llr, N * sizeof(double));
    for (int i = 0; i < N; i++) {
        /* Update LLR for bit i (simplified) */
        for (int s = n-1; s >= 0; s--) {
            int step = 1 << s;
            int block = i / step;
            int pos = i % step;
            if (block % 2 == 0) {
                int i1 = block * step + pos;
                int i2 = (block+1) * step + pos;
                if (i1 < N && i2 < N) {
                    double a = L[(s+1)*N+i1], b = L[(s+1)*N+i2];
                    double sa = (a >= 0) ? 1.0 : -1.0;
                    double sb = (b >= 0) ? 1.0 : -1.0;
                    double ma = fabs(a), mb = fabs(b);
                    L[s*N+i] = sa * sb * (ma < mb ? ma : mb);
                }
            } else {
                int i1 = (block-1) * step + pos;
                int i2 = block * step + pos;
                if (i1 < N && i2 < N) {
                    double a = L[(s+1)*N+i1], b = L[(s+1)*N+i2];
                    L[s*N+i] = b + a;
                }
            }
        }
        if (frozen_set[i]) u_hat[i] = 0;
        else u_hat[i] = (L[0*N+i] >= 0) ? 0 : 1;
    }
    /* Extract info bits */
    int di = 0;
    for (int i = 0; i < N && di < K; i++)
        if (!frozen_set[i]) decoded[di++] = u_hat[i];
    free(frozen_set); free(fb); free(L); free(u_hat);
}

/* ============================================================
 *  SECTION 10: INTERLEAVER
 * ============================================================ */

void hala_comm_interleave_random(const int *data, int *output,
                                  int *pattern, int n) {
    /* Fisher-Yates shuffle to generate pattern */
    for (int i = 0; i < n; i++) pattern[i] = i;
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(hala_comm_rand_uniform() * (i + 1));
        if (j > i) j = i;
        int tmp = pattern[i]; pattern[i] = pattern[j]; pattern[j] = tmp;
    }
    for (int i = 0; i < n; i++) output[i] = data[pattern[i]];
}

void hala_comm_interleave_block(const int *data, int *output,
                                 int *pattern, int n, int rows, int cols) {
    if (rows <= 0 || cols <= 0) {
        cols = (int)ceil(sqrt((double)n));
        rows = (int)ceil((double)n / cols);
    }
    int total = rows * cols;
    int *pad = (int *)calloc(total, sizeof(int));
    if (!pad) return;
    for (int i = 0; i < n; i++) pad[i] = data[i];
    /* Write by rows, read by columns */
    int idx = 0;
    for (int c = 0; c < cols; c++) {
        for (int r = 0; r < rows; r++) {
            int src = r * cols + c;
            if (idx < n) {
                pattern[idx] = (src < n) ? src : 0;
                output[idx] = pad[src];
                idx++;
            }
        }
    }
    free(pad);
}

void hala_comm_interleave_s_random(const int *data, int *output,
                                    int *pattern, int n, int S) {
    /* S-random interleaver: ensure |pattern[i]-pattern[j]| >= S for |i-j| < S */
    for (int i = 0; i < n; i++) pattern[i] = i;
    int max_attempts = 1000;
    for (int i = 0; i < n; i++) {
        for (int attempt = 0; attempt < max_attempts; attempt++) {
            int j = i + (int)(hala_comm_rand_uniform() * (n - i));
            if (j >= n) j = n - 1;
            int tmp = pattern[i]; pattern[i] = pattern[j]; pattern[j] = tmp;
            /* Check S-random constraint */
            int ok = 1;
            for (int k = (i - S + 1 > 0 ? i - S + 1 : 0); k < i; k++) {
                if (abs(pattern[i] - pattern[k]) < S) { ok = 0; break; }
            }
            if (ok) break;
            /* Undo swap */
            tmp = pattern[i]; pattern[i] = pattern[j]; pattern[j] = tmp;
        }
    }
    for (int i = 0; i < n; i++) output[i] = data[pattern[i]];
}

void hala_comm_deinterleave(const int *data, int *output,
                              const int *pattern, int n) {
    for (int i = 0; i < n; i++) output[pattern[i]] = data[i];
}

/* Repetition code */
void hala_comm_repetition_encode(const int *data, int *output, int n, int rep) {
    for (int i = 0; i < n; i++)
        for (int j = 0; j < rep; j++)
            output[i*rep+j] = data[i];
}

void hala_comm_repetition_decode(const int *rx, int *decoded, int n, int rep) {
    for (int i = 0; i < n; i++) {
        int sum = 0;
        for (int j = 0; j < rep; j++) sum += rx[i*rep+j];
        decoded[i] = (sum > rep/2) ? 1 : 0;
    }
}

/* Parity check */
void hala_comm_parity_encode(const int *data, int *output, int n, int odd) {
    memcpy(output, data, n * sizeof(int));
    int p = 0;
    for (int i = 0; i < n; i++) p ^= data[i];
    output[n] = odd ? (1 - p) : p;
}

int hala_comm_parity_check(const int *codeword, int n_plus_1, int odd) {
    int total = 0;
    for (int i = 0; i < n_plus_1; i++) total ^= codeword[i];
    return odd ? (total == 1) : (total == 0);
}

/* ============================================================
 *  SECTION 11: MODULATION - BPSK, QPSK, M-PSK, M-QAM
 * ============================================================ */

void hala_comm_bpsk_mod(const int *bits, double *sym_r, double *sym_i, int n) {
    for (int i = 0; i < n; i++) {
        sym_r[i] = bits[i] ? 1.0 : -1.0;
        sym_i[i] = 0.0;
    }
}

void hala_comm_bpsk_demod(const double *sym_r, const double *sym_i,
                           int *bits, int n) {
    (void)sym_i;
    for (int i = 0; i < n; i++) bits[i] = (sym_r[i] >= 0.0) ? 1 : 0;
}

void hala_comm_qpsk_mod(const int *bits, double *sym_r, double *sym_i, int nbits) {
    int nsym = nbits / 2;
    double s = 1.0 / sqrt(2.0);
    for (int i = 0; i < nsym; i++) {
        sym_r[i] = bits[2*i]     ? s : -s;
        sym_i[i] = bits[2*i + 1] ? s : -s;
    }
}

void hala_comm_qpsk_demod(const double *sym_r, const double *sym_i,
                           int *bits, int nsym) {
    for (int i = 0; i < nsym; i++) {
        bits[2*i]     = (sym_r[i] >= 0.0) ? 1 : 0;
        bits[2*i + 1] = (sym_i[i] >= 0.0) ? 1 : 0;
    }
}

void hala_comm_psk_mod(const int *bits, double *sym_r, double *sym_i,
                        int nbits, int M) {
    int k = hala_comm_log2i(M);
    int nsym = nbits / k;
    for (int i = 0; i < nsym; i++) {
        int val = 0;
        for (int b = 0; b < k; b++)
            val |= (bits[i*k+b] << (k-1-b));
        int gray = hala_comm_gray_enc(val);
        double angle = 2.0 * M_PI * gray / M;
        sym_r[i] = cos(angle);
        sym_i[i] = sin(angle);
    }
}

void hala_comm_psk_demod(const double *sym_r, const double *sym_i,
                          int *bits, int nsym, int M) {
    int k = hala_comm_log2i(M);
    for (int i = 0; i < nsym; i++) {
        double angle = atan2(sym_i[i], sym_r[i]);
        if (angle < 0) angle += 2.0 * M_PI;
        int idx = (int)round(angle * M / (2.0 * M_PI)) % M;
        int val = hala_comm_gray_dec(idx);
        for (int b = 0; b < k; b++)
            bits[i*k+b] = (val >> (k-1-b)) & 1;
    }
}

void hala_comm_qam_mod(const int *bits, double *sym_r, double *sym_i,
                        int nbits, int M) {
    int k = hala_comm_log2i(M);
    int sqrtM = (int)round(sqrt((double)M));
    int half = k / 2;
    int nsym = nbits / k;
    double norm = sqrt(2.0 * (M - 1) / 3.0);
    for (int i = 0; i < nsym; i++) {
        int val = 0;
        for (int b = 0; b < k; b++)
            val |= (bits[i*k+b] << (k-1-b));
        int gi = hala_comm_gray_dec(val >> half);
        int gq = hala_comm_gray_dec(val & ((1 << half) - 1));
        sym_r[i] = (2.0*gi - (sqrtM-1)) / norm;
        sym_i[i] = (2.0*gq - (sqrtM-1)) / norm;
    }
}

void hala_comm_qam_demod(const double *sym_r, const double *sym_i,
                          int *bits, int nsym, int M) {
    int k = hala_comm_log2i(M);
    int sqrtM = (int)round(sqrt((double)M));
    int half = k / 2;
    double norm = sqrt(2.0 * (M - 1) / 3.0);
    for (int i = 0; i < nsym; i++) {
        double ri = sym_r[i] * norm;
        double rq = sym_i[i] * norm;
        int gi = (int)round((ri + (sqrtM-1)) / 2.0);
        int gq = (int)round((rq + (sqrtM-1)) / 2.0);
        if (gi < 0) gi = 0; if (gi >= sqrtM) gi = sqrtM-1;
        if (gq < 0) gq = 0; if (gq >= sqrtM) gq = sqrtM-1;
        int val = (hala_comm_gray_enc(gi) << half) | hala_comm_gray_enc(gq);
        for (int b = 0; b < k; b++)
            bits[i*k+b] = (val >> (k-1-b)) & 1;
    }
}

void hala_comm_fsk_mod(const int *bits, double *sym_r, double *sym_i,
                        int nbits, int M, double freq_sep, double fs) {
    int k = hala_comm_log2i(M);
    int nsym = nbits / k;
    int sps = (int)(fs / freq_sep);
    if (sps < 1) sps = 1;
    for (int i = 0; i < nsym; i++) {
        int val = 0;
        for (int b = 0; b < k; b++) val |= (bits[i*k+b] << (k-1-b));
        double freq = (val - (M-1)/2.0) * freq_sep;
        for (int s = 0; s < sps; s++) {
            double t = (double)s / fs;
            int idx = i * sps + s;
            sym_r[idx] = cos(2.0 * M_PI * freq * t);
            sym_i[idx] = sin(2.0 * M_PI * freq * t);
        }
    }
}

void hala_comm_fsk_demod(const double *sym_r, const double *sym_i,
                          int *bits, int nsym, int M,
                          double freq_sep, double fs) {
    int k = hala_comm_log2i(M);
    int sps = (int)(fs / freq_sep);
    if (sps < 1) sps = 1;
    for (int i = 0; i < nsym; i++) {
        double max_corr = -1e30;
        int best = 0;
        for (int m = 0; m < M; m++) {
            double freq = (m - (M-1)/2.0) * freq_sep;
            double corr_r = 0, corr_i = 0;
            for (int s = 0; s < sps; s++) {
                double t = (double)s / fs;
                int idx = i * sps + s;
                double ref_r = cos(2.0*M_PI*freq*t);
                double ref_i = sin(2.0*M_PI*freq*t);
                corr_r += sym_r[idx]*ref_r + sym_i[idx]*ref_i;
                corr_i += sym_i[idx]*ref_r - sym_r[idx]*ref_i;
            }
            double mag = corr_r*corr_r + corr_i*corr_i;
            if (mag > max_corr) { max_corr = mag; best = m; }
        }
        for (int b = 0; b < k; b++)
            bits[i*k+b] = (best >> (k-1-b)) & 1;
    }
}

/* ============================================================
 *  SECTION 12: AM, FM, DPSK, CPM/MSK/GMSK, PAM
 * ============================================================ */

void hala_comm_am_mod(const double *signal, double *output, int n,
                       double fc, double fs, double mod_idx, int mode) {
    /* mode: 0=DSB-FC, 1=DSB-SC, 2=SSB (upper) */
    for (int i = 0; i < n; i++) {
        double t = (double)i / fs;
        double carrier = cos(2.0 * M_PI * fc * t);
        if (mode == 0)
            output[i] = (1.0 + mod_idx * signal[i]) * carrier;
        else if (mode == 1)
            output[i] = signal[i] * carrier;
        else
            output[i] = signal[i] * carrier; /* simplified SSB */
    }
}

void hala_comm_am_demod(const double *rx, double *output, int n,
                         double fc, double fs) {
    /* Envelope detection (rectify + lowpass) */
    for (int i = 0; i < n; i++) {
        double t = (double)i / fs;
        output[i] = rx[i] * cos(2.0 * M_PI * fc * t) * 2.0;
    }
    /* Simple moving average lowpass */
    int win = (int)(fs / fc);
    if (win < 2) win = 2;
    double *tmp = (double *)malloc(n * sizeof(double));
    if (!tmp) return;
    memcpy(tmp, output, n * sizeof(double));
    for (int i = 0; i < n; i++) {
        double sum = 0; int cnt = 0;
        for (int j = i - win/2; j <= i + win/2; j++) {
            if (j >= 0 && j < n) { sum += tmp[j]; cnt++; }
        }
        output[i] = sum / cnt;
    }
    free(tmp);
}

void hala_comm_fm_mod(const double *signal, double *output, int n,
                       double fc, double fs, double freq_dev) {
    double phase = 0.0;
    for (int i = 0; i < n; i++) {
        phase += 2.0 * M_PI * (fc + freq_dev * signal[i]) / fs;
        output[i] = cos(phase);
    }
}

void hala_comm_fm_demod(const double *rx, double *output, int n, double fs) {
    /* Differentiate phase */
    output[0] = 0.0;
    for (int i = 1; i < n; i++) {
        /* Approximate instantaneous frequency via zero-crossing or diff */
        double diff = rx[i] - rx[i-1];
        output[i] = diff * fs / (2.0 * M_PI);
    }
}

void hala_comm_dpsk_mod(const int *bits, double *sym_r, double *sym_i, int n) {
    double prev_r = 1.0, prev_i = 0.0;
    for (int i = 0; i < n; i++) {
        double angle = M_PI * bits[i];
        double cr = cos(angle), ci = sin(angle);
        double nr, ni;
        hala_comm_cmul(prev_r, prev_i, cr, ci, &nr, &ni);
        sym_r[i] = nr; sym_i[i] = ni;
        prev_r = nr; prev_i = ni;
    }
}

void hala_comm_dpsk_demod(const double *sym_r, const double *sym_i,
                           int *bits, int n) {
    for (int i = 0; i < n; i++) {
        if (i == 0) { bits[i] = 0; continue; }
        /* Differential: multiply current by conjugate of previous */
        double pr = sym_r[i-1], pi_v = -sym_i[i-1];
        double dr, di;
        hala_comm_cmul(sym_r[i], sym_i[i], pr, pi_v, &dr, &di);
        bits[i] = (dr < 0) ? 1 : 0;
    }
}

void hala_comm_msk_mod(const int *bits, double *sym_r, double *sym_i,
                        int n, int sps) {
    double phase = 0.0;
    for (int i = 0; i < n; i++) {
        double d = bits[i] ? 1.0 : -1.0;
        for (int s = 0; s < sps; s++) {
            double t = (double)s / sps;
            phase += M_PI * d / (2.0 * sps);
            int idx = i * sps + s;
            sym_r[idx] = cos(phase);
            sym_i[idx] = sin(phase);
        }
    }
}

void hala_comm_gmsk_mod(const int *bits, double *sym_r, double *sym_i,
                         int n, int sps, double bt) {
    /* Gaussian filter the NRZ data, then FM modulate */
    int total = n * sps;
    double *nrz = (double *)calloc(total, sizeof(double));
    if (!nrz) return;
    for (int i = 0; i < n; i++) {
        double d = bits[i] ? 1.0 : -1.0;
        for (int s = 0; s < sps; s++) nrz[i*sps+s] = d;
    }
    /* Gaussian filter */
    int flen = 3 * sps;
    double *gf = (double *)malloc((2*flen+1) * sizeof(double));
    if (!gf) { free(nrz); return; }
    double alpha = sqrt(log(2.0)/2.0) / bt;
    double gsum = 0;
    for (int i = -flen; i <= flen; i++) {
        double t = (double)i / sps;
        gf[i+flen] = sqrt(M_PI)/alpha * exp(-(M_PI*t/alpha)*(M_PI*t/alpha));
        gsum += gf[i+flen];
    }
    for (int i = 0; i <= 2*flen; i++) gf[i] /= gsum;
    /* Convolve */
    double *filtered = (double *)calloc(total, sizeof(double));
    if (!filtered) { free(nrz); free(gf); return; }
    for (int i = 0; i < total; i++) {
        for (int j = -flen; j <= flen; j++) {
            int idx = i - j;
            if (idx >= 0 && idx < total)
                filtered[i] += nrz[idx] * gf[j+flen];
        }
    }
    /* FM modulate */
    double phase = 0.0;
    for (int i = 0; i < total; i++) {
        phase += M_PI * filtered[i] / (2.0 * sps);
        sym_r[i] = cos(phase);
        sym_i[i] = sin(phase);
    }
    free(nrz); free(gf); free(filtered);
}

void hala_comm_pam_mod(const int *bits, double *symbols, int nbits, int M) {
    int k = hala_comm_log2i(M);
    int nsym = nbits / k;
    for (int i = 0; i < nsym; i++) {
        int val = 0;
        for (int b = 0; b < k; b++) val |= (bits[i*k+b] << (k-1-b));
        symbols[i] = 2.0 * val - (M - 1);
    }
}

void hala_comm_pam_demod(const double *symbols, int *bits, int nsym, int M) {
    int k = hala_comm_log2i(M);
    for (int i = 0; i < nsym; i++) {
        int val = (int)round((symbols[i] + (M-1)) / 2.0);
        if (val < 0) val = 0; if (val >= M) val = M-1;
        for (int b = 0; b < k; b++)
            bits[i*k+b] = (val >> (k-1-b)) & 1;
    }
}

/* ============================================================
 *  SECTION 13: CHANNEL MODELS
 * ============================================================ */

void hala_comm_awgn(const double *in_r, const double *in_i,
                     double *out_r, double *out_i, int n, double snr_db) {
    double snr_lin = pow(10.0, snr_db / 10.0);
    double noise_std = 1.0 / sqrt(2.0 * snr_lin);
    for (int i = 0; i < n; i++) {
        out_r[i] = in_r[i] + noise_std * hala_comm_rand_gauss();
        out_i[i] = in_i[i] + noise_std * hala_comm_rand_gauss();
    }
}

void hala_comm_awgn_real(const double *input, double *output,
                          int n, double snr_db) {
    double snr_lin = pow(10.0, snr_db / 10.0);
    double noise_std = 1.0 / sqrt(2.0 * snr_lin);
    for (int i = 0; i < n; i++)
        output[i] = input[i] + noise_std * hala_comm_rand_gauss();
}

void hala_comm_rayleigh_channel(const double *in_r, const double *in_i,
                                 double *out_r, double *out_i,
                                 double *h_r, double *h_i, int n) {
    for (int i = 0; i < n; i++) {
        h_r[i] = hala_comm_rand_gauss() / sqrt(2.0);
        h_i[i] = hala_comm_rand_gauss() / sqrt(2.0);
        double or_v, oi_v;
        hala_comm_cmul(in_r[i], in_i[i], h_r[i], h_i[i], &or_v, &oi_v);
        out_r[i] = or_v;
        out_i[i] = oi_v;
    }
}

void hala_comm_rician_channel(const double *in_r, const double *in_i,
                               double *out_r, double *out_i,
                               double *h_r, double *h_i,
                               int n, double K_factor) {
    double K_lin = pow(10.0, K_factor / 10.0);
    double los_amp = sqrt(K_lin / (K_lin + 1.0));
    double nlos_amp = sqrt(1.0 / (K_lin + 1.0));
    for (int i = 0; i < n; i++) {
        double scatter_r = hala_comm_rand_gauss() / sqrt(2.0);
        double scatter_i = hala_comm_rand_gauss() / sqrt(2.0);
        h_r[i] = los_amp + nlos_amp * scatter_r;
        h_i[i] = nlos_amp * scatter_i;
        double or_v, oi_v;
        hala_comm_cmul(in_r[i], in_i[i], h_r[i], h_i[i], &or_v, &oi_v);
        out_r[i] = or_v;
        out_i[i] = oi_v;
    }
}

/* Jakes Doppler model */
void hala_comm_jakes_model(double *h_r, double *h_i, int n,
                            double fd, double fs, int n_paths) {
    if (n_paths < 8) n_paths = 8;
    for (int i = 0; i < n; i++) { h_r[i] = 0; h_i[i] = 0; }
    double norm = 1.0 / sqrt((double)n_paths);
    for (int p = 0; p < n_paths; p++) {
        double alpha = (2.0 * M_PI * p) / n_paths;
        double theta = 2.0 * M_PI * hala_comm_rand_uniform();
        double cos_alpha = cos(alpha);
        for (int i = 0; i < n; i++) {
            double t = (double)i / fs;
            double phase = 2.0 * M_PI * fd * cos_alpha * t + theta;
            h_r[i] += norm * cos(phase);
            h_i[i] += norm * sin(phase);
        }
    }
}

/* Multipath channel */
void hala_comm_multipath_channel(const double *in_r, const double *in_i,
                                  double *out_r, double *out_i, int n,
                                  const double *delays, const double *gains_db,
                                  int n_taps, double fs) {
    for (int i = 0; i < n; i++) { out_r[i] = 0; out_i[i] = 0; }
    for (int t = 0; t < n_taps; t++) {
        int delay_samples = (int)round(delays[t] * fs);
        double gain = pow(10.0, gains_db[t] / 20.0);
        double tap_r = gain * hala_comm_rand_gauss() / sqrt(2.0);
        double tap_i = gain * hala_comm_rand_gauss() / sqrt(2.0);
        for (int i = 0; i < n; i++) {
            int j = i - delay_samples;
            if (j >= 0 && j < n) {
                double pr, pi_v;
                hala_comm_cmul(in_r[j], in_i[j], tap_r, tap_i, &pr, &pi_v);
                out_r[i] += pr;
                out_i[i] += pi_v;
            }
        }
    }
}

/* Doppler shift */
void hala_comm_doppler_shift(const double *in_r, const double *in_i,
                              double *out_r, double *out_i,
                              int n, double fd, double fs) {
    for (int i = 0; i < n; i++) {
        double t = (double)i / fs;
        double phase = 2.0 * M_PI * fd * t;
        double cr = cos(phase), ci = sin(phase);
        hala_comm_cmul(in_r[i], in_i[i], cr, ci, &out_r[i], &out_i[i]);
    }
}

/* ============================================================
 *  SECTION 14: PATH LOSS MODELS
 * ============================================================ */

double hala_comm_free_space_path_loss(double freq_hz, double dist_m) {
    if (dist_m < 1e-10) dist_m = 1e-10;
    double c = 3e8;
    double lambda = c / freq_hz;
    return 20.0*log10(4.0*M_PI*dist_m/lambda);
}

double hala_comm_log_distance_path_loss(double d, double d0,
                                         double pl_d0, double n_exp) {
    if (d < d0) d = d0;
    return pl_d0 + 10.0 * n_exp * log10(d / d0);
}

double hala_comm_okumura_hata(double freq_mhz, double h_bs, double h_ms,
                               double dist_km, int city_type) {
    /* city_type: 0=small/medium, 1=large */
    double a_hm;
    if (city_type == 0)
        a_hm = (1.1*log10(freq_mhz)-0.7)*h_ms - (1.56*log10(freq_mhz)-0.8);
    else {
        if (freq_mhz <= 300)
            a_hm = 8.29*pow(log10(1.54*h_ms),2) - 1.1;
        else
            a_hm = 3.2*pow(log10(11.75*h_ms),2) - 4.97;
    }
    double L = 69.55 + 26.16*log10(freq_mhz) - 13.82*log10(h_bs)
               - a_hm + (44.9 - 6.55*log10(h_bs))*log10(dist_km);
    return L;
}

double hala_comm_cost231_hata(double freq_mhz, double h_bs, double h_ms,
                               double dist_km, int metro) {
    double a_hm = (1.1*log10(freq_mhz)-0.7)*h_ms - (1.56*log10(freq_mhz)-0.8);
    double Cm = metro ? 3.0 : 0.0;
    double L = 46.3 + 33.9*log10(freq_mhz) - 13.82*log10(h_bs)
               - a_hm + (44.9 - 6.55*log10(h_bs))*log10(dist_km) + Cm;
    return L;
}

double hala_comm_mmwave_path_loss(double freq_ghz, double dist_m,
                                   int los, double h_bs, double h_ut) {
    /* 3GPP TR 38.901 UMi model */
    double fc = freq_ghz;
    double d3d = dist_m;
    if (d3d < 1.0) d3d = 1.0;
    double d_bp = 4.0 * (h_bs - 1.0) * (h_ut - 1.0) * fc * 1e9 / 3e8;
    if (los) {
        if (d3d <= d_bp)
            return 32.4 + 21.0*log10(d3d) + 20.0*log10(fc);
        else
            return 32.4 + 40.0*log10(d3d) + 20.0*log10(fc)
                   - 9.5*log10(d_bp*d_bp + (h_bs-h_ut)*(h_bs-h_ut));
    } else {
        double pl_los;
        if (d3d <= d_bp)
            pl_los = 32.4 + 21.0*log10(d3d) + 20.0*log10(fc);
        else
            pl_los = 32.4 + 40.0*log10(d3d) + 20.0*log10(fc)
                     - 9.5*log10(d_bp*d_bp + (h_bs-h_ut)*(h_bs-h_ut));
        double pl_nlos = 35.3*log10(d3d) + 22.4 + 21.3*log10(fc) - 0.3*(h_ut-1.5);
        return (pl_nlos > pl_los) ? pl_nlos : pl_los;
    }
}

double hala_comm_atmospheric_loss(double freq_ghz, double dist_km) {
    /* Simplified atmospheric absorption (ITU-R P.676) */
    double att;
    if (freq_ghz < 10) att = 0.01;
    else if (freq_ghz < 60) att = 0.1 + 0.01 * (freq_ghz - 10);
    else if (freq_ghz < 70) att = 15.0; /* O2 absorption peak ~60 GHz */
    else att = 0.5 + 0.005 * (freq_ghz - 70);
    return att * dist_km;
}

double hala_comm_rain_attenuation(double freq_ghz, double dist_km,
                                   double rain_rate, int polarization) {
    /* ITU-R P.838 simplified */
    double k, alpha;
    if (polarization == 0) { /* horizontal */
        k = 0.0001 * pow(freq_ghz, 1.6);
        alpha = 1.0 + 0.01 * freq_ghz;
    } else { /* vertical */
        k = 0.00007 * pow(freq_ghz, 1.6);
        alpha = 1.0 + 0.01 * freq_ghz;
    }
    if (alpha > 1.3) alpha = 1.3;
    double gamma_r = k * pow(rain_rate, alpha);
    return gamma_r * dist_km;
}

/* ============================================================
 *  SECTION 15: MIMO
 * ============================================================ */

void hala_comm_mimo_channel(double *H_r, double *H_i, int n_rx, int n_tx) {
    for (int i = 0; i < n_rx * n_tx; i++) {
        H_r[i] = hala_comm_rand_gauss() / sqrt(2.0);
        H_i[i] = hala_comm_rand_gauss() / sqrt(2.0);
    }
}

/* ZF detector: x_hat = (H^H * H)^{-1} * H^H * y */
void hala_comm_mimo_zf(const double *H_r, const double *H_i,
                        const double *y_r, const double *y_i,
                        double *x_r, double *x_i,
                        int n_rx, int n_tx) {
    /* H^H (n_tx x n_rx) */
    double *HH_r = (double *)calloc(n_tx*n_rx, sizeof(double));
    double *HH_i = (double *)calloc(n_tx*n_rx, sizeof(double));
    /* G = H^H * H (n_tx x n_tx) */
    double *G_r = (double *)calloc(n_tx*n_tx, sizeof(double));
    double *G_i = (double *)calloc(n_tx*n_tx, sizeof(double));
    /* z = H^H * y (n_tx) */
    double *z_r = (double *)calloc(n_tx, sizeof(double));
    double *z_i = (double *)calloc(n_tx, sizeof(double));
    if (!HH_r||!HH_i||!G_r||!G_i||!z_r||!z_i) goto zf_end;

    /* H^H = conj(H)^T */
    for (int i = 0; i < n_tx; i++)
        for (int j = 0; j < n_rx; j++) {
            HH_r[i*n_rx+j] = H_r[j*n_tx+i];
            HH_i[i*n_rx+j] = -H_i[j*n_tx+i];
        }
    /* G = H^H * H */
    for (int i = 0; i < n_tx; i++)
        for (int j = 0; j < n_tx; j++) {
            double sr = 0, si = 0;
            for (int k = 0; k < n_rx; k++) {
                double tr, ti;
                hala_comm_cmul(HH_r[i*n_rx+k], HH_i[i*n_rx+k],
                               H_r[k*n_tx+j], H_i[k*n_tx+j], &tr, &ti);
                sr += tr; si += ti;
            }
            G_r[i*n_tx+j] = sr; G_i[i*n_tx+j] = si;
        }
    /* z = H^H * y */
    for (int i = 0; i < n_tx; i++) {
        double sr = 0, si = 0;
        for (int k = 0; k < n_rx; k++) {
            double tr, ti;
            hala_comm_cmul(HH_r[i*n_rx+k], HH_i[i*n_rx+k],
                           y_r[k], y_i[k], &tr, &ti);
            sr += tr; si += ti;
        }
        z_r[i] = sr; z_i[i] = si;
    }
    /* Solve G * x = z via Gauss elimination (complex) */
    {
        double *aug_r = (double *)calloc(n_tx*(n_tx+1), sizeof(double));
        double *aug_i = (double *)calloc(n_tx*(n_tx+1), sizeof(double));
        if (!aug_r||!aug_i) { free(aug_r); free(aug_i); goto zf_end; }
        for (int i = 0; i < n_tx; i++) {
            for (int j = 0; j < n_tx; j++) {
                aug_r[i*(n_tx+1)+j] = G_r[i*n_tx+j];
                aug_i[i*(n_tx+1)+j] = G_i[i*n_tx+j];
            }
            aug_r[i*(n_tx+1)+n_tx] = z_r[i];
            aug_i[i*(n_tx+1)+n_tx] = z_i[i];
        }
        for (int col = 0; col < n_tx; col++) {
            /* Pivot */
            int piv = col;
            double pmax = aug_r[col*(n_tx+1)+col]*aug_r[col*(n_tx+1)+col]
                        + aug_i[col*(n_tx+1)+col]*aug_i[col*(n_tx+1)+col];
            for (int row = col+1; row < n_tx; row++) {
                double m = aug_r[row*(n_tx+1)+col]*aug_r[row*(n_tx+1)+col]
                         + aug_i[row*(n_tx+1)+col]*aug_i[row*(n_tx+1)+col];
                if (m > pmax) { pmax = m; piv = row; }
            }
            if (piv != col) {
                for (int j = 0; j <= n_tx; j++) {
                    double tr = aug_r[col*(n_tx+1)+j]; double ti = aug_i[col*(n_tx+1)+j];
                    aug_r[col*(n_tx+1)+j] = aug_r[piv*(n_tx+1)+j];
                    aug_i[col*(n_tx+1)+j] = aug_i[piv*(n_tx+1)+j];
                    aug_r[piv*(n_tx+1)+j] = tr; aug_i[piv*(n_tx+1)+j] = ti;
                }
            }
            double pr = aug_r[col*(n_tx+1)+col], pi_v = aug_i[col*(n_tx+1)+col];
            double pmag2 = pr*pr + pi_v*pi_v;
            if (pmag2 < 1e-30) continue;
            for (int row = col+1; row < n_tx; row++) {
                double fr, fi;
                /* f = aug[row][col] / aug[col][col] */
                hala_comm_cmul(aug_r[row*(n_tx+1)+col], aug_i[row*(n_tx+1)+col],
                               pr, -pi_v, &fr, &fi);
                fr /= pmag2; fi /= pmag2;
                for (int j = col; j <= n_tx; j++) {
                    double tr, ti;
                    hala_comm_cmul(fr, fi, aug_r[col*(n_tx+1)+j], aug_i[col*(n_tx+1)+j], &tr, &ti);
                    aug_r[row*(n_tx+1)+j] -= tr;
                    aug_i[row*(n_tx+1)+j] -= ti;
                }
            }
        }
        /* Back substitution */
        for (int i = n_tx-1; i >= 0; i--) {
            double sr = aug_r[i*(n_tx+1)+n_tx], si = aug_i[i*(n_tx+1)+n_tx];
            for (int j = i+1; j < n_tx; j++) {
                double tr, ti;
                hala_comm_cmul(aug_r[i*(n_tx+1)+j], aug_i[i*(n_tx+1)+j],
                               x_r[j], x_i[j], &tr, &ti);
                sr -= tr; si -= ti;
            }
            double dr = aug_r[i*(n_tx+1)+i], di = aug_i[i*(n_tx+1)+i];
            double dm = dr*dr + di*di;
            if (dm < 1e-30) dm = 1e-30;
            hala_comm_cmul(sr, si, dr, -di, &x_r[i], &x_i[i]);
            x_r[i] /= dm; x_i[i] /= dm;
        }
        free(aug_r); free(aug_i);
    }
zf_end:
    free(HH_r); free(HH_i); free(G_r); free(G_i); free(z_r); free(z_i);
}

/* MMSE detector: x_hat = (H^H*H + sigma^2*I)^{-1} * H^H * y */
void hala_comm_mimo_mmse(const double *H_r, const double *H_i,
                          const double *y_r, const double *y_i,
                          double *x_r, double *x_i,
                          int n_rx, int n_tx, double noise_var) {
    /* Same as ZF but add noise_var to diagonal of G */
    double *HH_r = (double *)calloc(n_tx*n_rx, sizeof(double));
    double *HH_i = (double *)calloc(n_tx*n_rx, sizeof(double));
    double *G_r = (double *)calloc(n_tx*n_tx, sizeof(double));
    double *G_i = (double *)calloc(n_tx*n_tx, sizeof(double));
    double *z_r = (double *)calloc(n_tx, sizeof(double));
    double *z_i = (double *)calloc(n_tx, sizeof(double));
    if (!HH_r||!HH_i||!G_r||!G_i||!z_r||!z_i) goto mmse_end;
    for (int i = 0; i < n_tx; i++)
        for (int j = 0; j < n_rx; j++) {
            HH_r[i*n_rx+j] = H_r[j*n_tx+i];
            HH_i[i*n_rx+j] = -H_i[j*n_tx+i];
        }
    for (int i = 0; i < n_tx; i++)
        for (int j = 0; j < n_tx; j++) {
            double sr = 0, si = 0;
            for (int k = 0; k < n_rx; k++) {
                double tr, ti;
                hala_comm_cmul(HH_r[i*n_rx+k], HH_i[i*n_rx+k],
                               H_r[k*n_tx+j], H_i[k*n_tx+j], &tr, &ti);
                sr += tr; si += ti;
            }
            G_r[i*n_tx+j] = sr; G_i[i*n_tx+j] = si;
            if (i == j) G_r[i*n_tx+j] += noise_var;
        }
    for (int i = 0; i < n_tx; i++) {
        double sr = 0, si = 0;
        for (int k = 0; k < n_rx; k++) {
            double tr, ti;
            hala_comm_cmul(HH_r[i*n_rx+k], HH_i[i*n_rx+k], y_r[k], y_i[k], &tr, &ti);
            sr += tr; si += ti;
        }
        z_r[i] = sr; z_i[i] = si;
    }
    /* Reuse ZF solver logic inline */
    {
        double *a_r = (double *)calloc(n_tx*(n_tx+1), sizeof(double));
        double *a_i = (double *)calloc(n_tx*(n_tx+1), sizeof(double));
        if (!a_r||!a_i) { free(a_r); free(a_i); goto mmse_end; }
        for (int i = 0; i < n_tx; i++) {
            for (int j = 0; j < n_tx; j++) {
                a_r[i*(n_tx+1)+j] = G_r[i*n_tx+j];
                a_i[i*(n_tx+1)+j] = G_i[i*n_tx+j];
            }
            a_r[i*(n_tx+1)+n_tx] = z_r[i];
            a_i[i*(n_tx+1)+n_tx] = z_i[i];
        }
        for (int col = 0; col < n_tx; col++) {
            int piv = col;
            double pmax = a_r[col*(n_tx+1)+col]*a_r[col*(n_tx+1)+col]
                        + a_i[col*(n_tx+1)+col]*a_i[col*(n_tx+1)+col];
            for (int row = col+1; row < n_tx; row++) {
                double m = a_r[row*(n_tx+1)+col]*a_r[row*(n_tx+1)+col]
                         + a_i[row*(n_tx+1)+col]*a_i[row*(n_tx+1)+col];
                if (m > pmax) { pmax = m; piv = row; }
            }
            if (piv != col)
                for (int j = 0; j <= n_tx; j++) {
                    double tr = a_r[col*(n_tx+1)+j]; double ti = a_i[col*(n_tx+1)+j];
                    a_r[col*(n_tx+1)+j] = a_r[piv*(n_tx+1)+j]; a_i[col*(n_tx+1)+j] = a_i[piv*(n_tx+1)+j];
                    a_r[piv*(n_tx+1)+j] = tr; a_i[piv*(n_tx+1)+j] = ti;
                }
            double pr = a_r[col*(n_tx+1)+col], piv_i = a_i[col*(n_tx+1)+col];
            double pm2 = pr*pr + piv_i*piv_i;
            if (pm2 < 1e-30) continue;
            for (int row = col+1; row < n_tx; row++) {
                double fr, fi;
                hala_comm_cmul(a_r[row*(n_tx+1)+col], a_i[row*(n_tx+1)+col], pr, -piv_i, &fr, &fi);
                fr /= pm2; fi /= pm2;
                for (int j = col; j <= n_tx; j++) {
                    double tr, ti;
                    hala_comm_cmul(fr, fi, a_r[col*(n_tx+1)+j], a_i[col*(n_tx+1)+j], &tr, &ti);
                    a_r[row*(n_tx+1)+j] -= tr; a_i[row*(n_tx+1)+j] -= ti;
                }
            }
        }
        for (int i = n_tx-1; i >= 0; i--) {
            double sr = a_r[i*(n_tx+1)+n_tx], si = a_i[i*(n_tx+1)+n_tx];
            for (int j = i+1; j < n_tx; j++) {
                double tr, ti;
                hala_comm_cmul(a_r[i*(n_tx+1)+j], a_i[i*(n_tx+1)+j], x_r[j], x_i[j], &tr, &ti);
                sr -= tr; si -= ti;
            }
            double dr = a_r[i*(n_tx+1)+i], di = a_i[i*(n_tx+1)+i];
            double dm = dr*dr + di*di; if (dm < 1e-30) dm = 1e-30;
            hala_comm_cmul(sr, si, dr, -di, &x_r[i], &x_i[i]);
            x_r[i] /= dm; x_i[i] /= dm;
        }
        free(a_r); free(a_i);
    }
mmse_end:
    free(HH_r); free(HH_i); free(G_r); free(G_i); free(z_r); free(z_i);
}

/* Alamouti STBC (2x1 or 2xN_rx) encode */
void hala_comm_alamouti_encode(const double *s_r, const double *s_i,
                                double *tx0_r, double *tx0_i,
                                double *tx1_r, double *tx1_i, int n_pairs) {
    for (int i = 0; i < n_pairs; i++) {
        int i0 = 2*i, i1 = 2*i+1;
        /* Time slot 0: tx0=s0, tx1=s1 */
        tx0_r[i0] = s_r[i0]; tx0_i[i0] = s_i[i0];
        tx1_r[i0] = s_r[i1]; tx1_i[i0] = s_i[i1];
        /* Time slot 1: tx0=-s1*, tx1=s0* */
        tx0_r[i1] = -s_r[i1]; tx0_i[i1] = s_i[i1];
        tx1_r[i1] = s_r[i0];  tx1_i[i1] = -s_i[i0];
    }
}

void hala_comm_alamouti_decode(const double *rx_r, const double *rx_i,
                                const double *h0_r, const double *h0_i,
                                const double *h1_r, const double *h1_i,
                                double *out_r, double *out_i, int n_pairs) {
    for (int i = 0; i < n_pairs; i++) {
        int i0 = 2*i, i1 = 2*i+1;
        double r0r = rx_r[i0], r0i = rx_i[i0];
        double r1r = rx_r[i1], r1i = rx_i[i1];
        /* h0*, h1* */
        double h0cr = h0_r[i], h0ci = -h0_i[i];
        double h1cr = h1_r[i], h1ci = -h1_i[i];
        double norm = h0_r[i]*h0_r[i]+h0_i[i]*h0_i[i]+h1_r[i]*h1_r[i]+h1_i[i]*h1_i[i];
        if (norm < 1e-30) norm = 1e-30;
        /* s0_hat = h0* * r0 + h1 * r1* */
        double t1r, t1i, t2r, t2i;
        hala_comm_cmul(h0cr, h0ci, r0r, r0i, &t1r, &t1i);
        hala_comm_cmul(h1_r[i], h1_i[i], r1r, -r1i, &t2r, &t2i);
        out_r[2*i] = (t1r+t2r)/norm; out_i[2*i] = (t1i+t2i)/norm;
        /* s1_hat = h1* * r0 - h0 * r1* */
        hala_comm_cmul(h1cr, h1ci, r0r, r0i, &t1r, &t1i);
        hala_comm_cmul(h0_r[i], h0_i[i], r1r, -r1i, &t2r, &t2i);
        out_r[2*i+1] = (t1r-t2r)/norm; out_i[2*i+1] = (t1i-t2i)/norm;
    }
}

/* MRC combining */
void hala_comm_mrc_combine(const double *rx_r, const double *rx_i,
                            const double *h_r, const double *h_i,
                            double *out_r, double *out_i,
                            int n_sym, int n_rx) {
    for (int i = 0; i < n_sym; i++) {
        double sr = 0, si = 0, norm = 0;
        for (int j = 0; j < n_rx; j++) {
            double hr = h_r[j*n_sym+i], hi = h_i[j*n_sym+i];
            double rr = rx_r[j*n_sym+i], ri = rx_i[j*n_sym+i];
            double tr, ti;
            hala_comm_cmul(hr, -hi, rr, ri, &tr, &ti);
            sr += tr; si += ti;
            norm += hr*hr + hi*hi;
        }
        if (norm < 1e-30) norm = 1e-30;
        out_r[i] = sr / norm; out_i[i] = si / norm;
    }
}

/* EGC combining */
void hala_comm_egc_combine(const double *rx_r, const double *rx_i,
                            const double *h_r, const double *h_i,
                            double *out_r, double *out_i,
                            int n_sym, int n_rx) {
    for (int i = 0; i < n_sym; i++) {
        double sr = 0, si = 0;
        for (int j = 0; j < n_rx; j++) {
            double hr = h_r[j*n_sym+i], hi = h_i[j*n_sym+i];
            double mag = sqrt(hr*hr + hi*hi);
            if (mag < 1e-30) mag = 1e-30;
            double pr = hr/mag, pi_v = -hi/mag;
            double tr, ti;
            hala_comm_cmul(pr, pi_v, rx_r[j*n_sym+i], rx_i[j*n_sym+i], &tr, &ti);
            sr += tr; si += ti;
        }
        out_r[i] = sr / n_rx; out_i[i] = si / n_rx;
    }
}

/* SC combining */
void hala_comm_sc_combine(const double *rx_r, const double *rx_i,
                           const double *h_r, const double *h_i,
                           double *out_r, double *out_i,
                           int n_sym, int n_rx) {
    for (int i = 0; i < n_sym; i++) {
        double best_snr = -1; int best_j = 0;
        for (int j = 0; j < n_rx; j++) {
            double mag2 = h_r[j*n_sym+i]*h_r[j*n_sym+i] + h_i[j*n_sym+i]*h_i[j*n_sym+i];
            if (mag2 > best_snr) { best_snr = mag2; best_j = j; }
        }
        out_r[i] = rx_r[best_j*n_sym+i];
        out_i[i] = rx_i[best_j*n_sym+i];
    }
}

/* MIMO capacity */
double hala_comm_mimo_capacity(const double *H_r, const double *H_i,
                                int n_rx, int n_tx, double snr_db) {
    double snr = pow(10.0, snr_db / 10.0);
    /* C = log2(det(I + SNR/n_tx * H * H^H)) */
    /* For small matrices, compute via eigenvalues of H*H^H */
    /* Simplified: sum of log2(1 + snr/n_tx * |h_ij|^2) for diagonal approx */
    int min_dim = (n_rx < n_tx) ? n_rx : n_tx;
    double cap = 0;
    /* Compute H*H^H diagonal elements as approximation */
    for (int i = 0; i < n_rx; i++) {
        double row_pow = 0;
        for (int j = 0; j < n_tx; j++) {
            double hr = H_r[i*n_tx+j], hi = H_i[i*n_tx+j];
            row_pow += hr*hr + hi*hi;
        }
        cap += log2(1.0 + snr / n_tx * row_pow);
    }
    return cap;
}

/* ============================================================
 *  SECTION 16: OFDM
 * ============================================================ */

/* Simple DFT/IDFT (no FFT library dependency) */
static void hala_comm_dft(const double *xr, const double *xi,
                           double *Xr, double *Xi, int N, int inverse) {
    double sign = inverse ? 1.0 : -1.0;
    double norm = inverse ? 1.0 / N : 1.0;
    for (int k = 0; k < N; k++) {
        double sr = 0, si = 0;
        for (int n = 0; n < N; n++) {
            double angle = sign * 2.0 * M_PI * k * n / N;
            double cr = cos(angle), ci = sin(angle);
            sr += xr[n]*cr - xi[n]*ci;
            si += xr[n]*ci + xi[n]*cr;
        }
        Xr[k] = sr * norm;
        Xi[k] = si * norm;
    }
}

void hala_comm_ofdm_mod(const double *sym_r, const double *sym_i,
                          double *out_r, double *out_i,
                          int n_sub, int cp_len) {
    int total = n_sub + cp_len;
    /* IFFT */
    double *ifft_r = (double *)malloc(n_sub * sizeof(double));
    double *ifft_i = (double *)malloc(n_sub * sizeof(double));
    if (!ifft_r || !ifft_i) { free(ifft_r); free(ifft_i); return; }
    hala_comm_dft(sym_r, sym_i, ifft_r, ifft_i, n_sub, 1);
    /* Add cyclic prefix */
    for (int i = 0; i < cp_len; i++) {
        out_r[i] = ifft_r[n_sub - cp_len + i];
        out_i[i] = ifft_i[n_sub - cp_len + i];
    }
    memcpy(out_r + cp_len, ifft_r, n_sub * sizeof(double));
    memcpy(out_i + cp_len, ifft_i, n_sub * sizeof(double));
    free(ifft_r); free(ifft_i);
}

void hala_comm_ofdm_demod(const double *in_r, const double *in_i,
                            double *sym_r, double *sym_i,
                            int n_sub, int cp_len) {
    /* Remove cyclic prefix and FFT */
    hala_comm_dft(in_r + cp_len, in_i + cp_len, sym_r, sym_i, n_sub, 0);
}

/* OFDM multi-symbol */
void hala_comm_ofdm_mod_multi(const double *sym_r, const double *sym_i,
                               double *out_r, double *out_i,
                               int n_sub, int cp_len, int n_symbols) {
    int sym_total = n_sub + cp_len;
    for (int s = 0; s < n_symbols; s++) {
        hala_comm_ofdm_mod(sym_r + s*n_sub, sym_i + s*n_sub,
                            out_r + s*sym_total, out_i + s*sym_total,
                            n_sub, cp_len);
    }
}

void hala_comm_ofdm_demod_multi(const double *in_r, const double *in_i,
                                  double *sym_r, double *sym_i,
                                  int n_sub, int cp_len, int n_symbols) {
    int sym_total = n_sub + cp_len;
    for (int s = 0; s < n_symbols; s++) {
        hala_comm_ofdm_demod(in_r + s*sym_total, in_i + s*sym_total,
                              sym_r + s*n_sub, sym_i + s*n_sub,
                              n_sub, cp_len);
    }
}

/* PAPR calculation */
double hala_comm_ofdm_papr(const double *sig_r, const double *sig_i, int n) {
    double peak = 0, avg = 0;
    for (int i = 0; i < n; i++) {
        double p = sig_r[i]*sig_r[i] + sig_i[i]*sig_i[i];
        if (p > peak) peak = p;
        avg += p;
    }
    avg /= n;
    if (avg < 1e-30) return 0.0;
    return 10.0 * log10(peak / avg);
}

/* PAPR reduction: clipping */
void hala_comm_ofdm_clip(double *sig_r, double *sig_i, int n, double clip_ratio) {
    double avg_pow = 0;
    for (int i = 0; i < n; i++)
        avg_pow += sig_r[i]*sig_r[i] + sig_i[i]*sig_i[i];
    avg_pow /= n;
    double threshold = clip_ratio * sqrt(avg_pow);
    for (int i = 0; i < n; i++) {
        double mag = sqrt(sig_r[i]*sig_r[i] + sig_i[i]*sig_i[i]);
        if (mag > threshold) {
            double scale = threshold / mag;
            sig_r[i] *= scale;
            sig_i[i] *= scale;
        }
    }
}

/* PAPR reduction: SLM (Selected Mapping) */
void hala_comm_ofdm_slm(const double *sym_r, const double *sym_i,
                          double *out_r, double *out_i,
                          int n_sub, int cp_len, int n_candidates) {
    int total = n_sub + cp_len;
    double best_papr = 1e30;
    double *cand_r = (double *)malloc(total * sizeof(double));
    double *cand_i = (double *)malloc(total * sizeof(double));
    double *phase_r = (double *)malloc(n_sub * sizeof(double));
    double *phase_i = (double *)malloc(n_sub * sizeof(double));
    if (!cand_r||!cand_i||!phase_r||!phase_i) {
        free(cand_r); free(cand_i); free(phase_r); free(phase_i); return;
    }
    for (int c = 0; c < n_candidates; c++) {
        /* Generate random phase sequence */
        for (int i = 0; i < n_sub; i++) {
            double angle = 2.0 * M_PI * hala_comm_rand_uniform();
            double pr = cos(angle), pi_v = sin(angle);
            double tr, ti;
            hala_comm_cmul(sym_r[i], sym_i[i], pr, pi_v, &tr, &ti);
            phase_r[i] = tr; phase_i[i] = ti;
        }
        hala_comm_ofdm_mod(phase_r, phase_i, cand_r, cand_i, n_sub, cp_len);
        double papr = hala_comm_ofdm_papr(cand_r, cand_i, total);
        if (papr < best_papr) {
            best_papr = papr;
            memcpy(out_r, cand_r, total * sizeof(double));
            memcpy(out_i, cand_i, total * sizeof(double));
        }
    }
    free(cand_r); free(cand_i); free(phase_r); free(phase_i);
}

/* SC-FDMA (DFT-spread OFDM) */
void hala_comm_scfdma_mod(const double *sym_r, const double *sym_i,
                           double *out_r, double *out_i,
                           int n_data, int n_sub, int cp_len) {
    /* DFT spread */
    double *spread_r = (double *)calloc(n_sub, sizeof(double));
    double *spread_i = (double *)calloc(n_sub, sizeof(double));
    double *dft_r = (double *)malloc(n_data * sizeof(double));
    double *dft_i = (double *)malloc(n_data * sizeof(double));
    if (!spread_r||!spread_i||!dft_r||!dft_i) {
        free(spread_r); free(spread_i); free(dft_r); free(dft_i); return;
    }
    hala_comm_dft(sym_r, sym_i, dft_r, dft_i, n_data, 0);
    /* Map to subcarriers (centered) */
    int offset = (n_sub - n_data) / 2;
    for (int i = 0; i < n_data; i++) {
        spread_r[offset+i] = dft_r[i];
        spread_i[offset+i] = dft_i[i];
    }
    hala_comm_ofdm_mod(spread_r, spread_i, out_r, out_i, n_sub, cp_len);
    free(spread_r); free(spread_i); free(dft_r); free(dft_i);
}

void hala_comm_scfdma_demod(const double *in_r, const double *in_i,
                              double *sym_r, double *sym_i,
                              int n_data, int n_sub, int cp_len) {
    double *freq_r = (double *)malloc(n_sub * sizeof(double));
    double *freq_i = (double *)malloc(n_sub * sizeof(double));
    if (!freq_r||!freq_i) { free(freq_r); free(freq_i); return; }
    hala_comm_ofdm_demod(in_r, in_i, freq_r, freq_i, n_sub, cp_len);
    int offset = (n_sub - n_data) / 2;
    double *sub_r = (double *)malloc(n_data * sizeof(double));
    double *sub_i = (double *)malloc(n_data * sizeof(double));
    if (!sub_r||!sub_i) { free(freq_r); free(freq_i); free(sub_r); free(sub_i); return; }
    for (int i = 0; i < n_data; i++) {
        sub_r[i] = freq_r[offset+i];
        sub_i[i] = freq_i[offset+i];
    }
    hala_comm_dft(sub_r, sub_i, sym_r, sym_i, n_data, 1);
    free(freq_r); free(freq_i); free(sub_r); free(sub_i);
}

/* ============================================================
 *  SECTION 17: CHANNEL ESTIMATION
 * ============================================================ */

void hala_comm_estimate_ls(const double *rx_r, const double *rx_i,
                            const double *pilot_r, const double *pilot_i,
                            double *h_r, double *h_i, int n) {
    for (int i = 0; i < n; i++) {
        double pr = pilot_r[i], pi_v = pilot_i[i];
        double mag2 = pr*pr + pi_v*pi_v;
        if (mag2 < 1e-30) mag2 = 1e-30;
        /* H = Y / X = Y * conj(X) / |X|^2 */
        hala_comm_cmul(rx_r[i], rx_i[i], pr, -pi_v, &h_r[i], &h_i[i]);
        h_r[i] /= mag2;
        h_i[i] /= mag2;
    }
}

void hala_comm_estimate_mmse(const double *rx_r, const double *rx_i,
                              const double *pilot_r, const double *pilot_i,
                              double *h_r, double *h_i,
                              int n, double noise_var) {
    /* MMSE: H_mmse = R_hh * (R_hh + sigma^2 * (X*X^H)^{-1})^{-1} * H_ls */
    /* Simplified: H_mmse[k] = H_ls[k] * SNR[k] / (1 + SNR[k]) */
    double *hls_r = (double *)malloc(n * sizeof(double));
    double *hls_i = (double *)malloc(n * sizeof(double));
    if (!hls_r || !hls_i) { free(hls_r); free(hls_i); return; }
    hala_comm_estimate_ls(rx_r, rx_i, pilot_r, pilot_i, hls_r, hls_i, n);
    for (int i = 0; i < n; i++) {
        double px = pilot_r[i]*pilot_r[i] + pilot_i[i]*pilot_i[i];
        double snr_k = px / (noise_var + 1e-30);
        double w = snr_k / (1.0 + snr_k);
        h_r[i] = hls_r[i] * w;
        h_i[i] = hls_i[i] * w;
    }
    free(hls_r); free(hls_i);
}

/* Interpolate channel estimates from pilot positions to all subcarriers */
void hala_comm_channel_interpolate(const double *h_pilot_r, const double *h_pilot_i,
                                    const int *pilot_pos, int n_pilots,
                                    double *h_r, double *h_i, int n_sub) {
    /* Linear interpolation */
    for (int i = 0; i < n_sub; i++) { h_r[i] = 0; h_i[i] = 0; }
    /* Copy pilot values */
    for (int p = 0; p < n_pilots; p++) {
        if (pilot_pos[p] >= 0 && pilot_pos[p] < n_sub) {
            h_r[pilot_pos[p]] = h_pilot_r[p];
            h_i[pilot_pos[p]] = h_pilot_i[p];
        }
    }
    /* Interpolate between pilots */
    for (int p = 0; p < n_pilots - 1; p++) {
        int p0 = pilot_pos[p], p1 = pilot_pos[p+1];
        if (p0 < 0 || p1 < 0 || p0 >= n_sub || p1 >= n_sub) continue;
        for (int i = p0 + 1; i < p1; i++) {
            double alpha = (double)(i - p0) / (p1 - p0);
            h_r[i] = h_pilot_r[p] * (1-alpha) + h_pilot_r[p+1] * alpha;
            h_i[i] = h_pilot_i[p] * (1-alpha) + h_pilot_i[p+1] * alpha;
        }
    }
    /* Extrapolate edges */
    if (n_pilots > 0) {
        for (int i = 0; i < pilot_pos[0]; i++) {
            h_r[i] = h_pilot_r[0]; h_i[i] = h_pilot_i[0];
        }
        for (int i = pilot_pos[n_pilots-1]+1; i < n_sub; i++) {
            h_r[i] = h_pilot_r[n_pilots-1]; h_i[i] = h_pilot_i[n_pilots-1];
        }
    }
}

/* ============================================================
 *  SECTION 18: EQUALIZERS
 * ============================================================ */

void hala_comm_equalize_zf(const double *rx_r, const double *rx_i,
                            const double *h_r, const double *h_i,
                            double *out_r, double *out_i, int n) {
    for (int i = 0; i < n; i++) {
        double mag2 = h_r[i]*h_r[i] + h_i[i]*h_i[i];
        if (mag2 < 1e-30) mag2 = 1e-30;
        hala_comm_cmul(rx_r[i], rx_i[i], h_r[i], -h_i[i], &out_r[i], &out_i[i]);
        out_r[i] /= mag2;
        out_i[i] /= mag2;
    }
}

void hala_comm_equalize_mmse(const double *rx_r, const double *rx_i,
                              const double *h_r, const double *h_i,
                              double *out_r, double *out_i,
                              int n, double noise_var) {
    for (int i = 0; i < n; i++) {
        double mag2 = h_r[i]*h_r[i] + h_i[i]*h_i[i];
        double denom = mag2 + noise_var;
        if (denom < 1e-30) denom = 1e-30;
        hala_comm_cmul(rx_r[i], rx_i[i], h_r[i], -h_i[i], &out_r[i], &out_i[i]);
        out_r[i] /= denom;
        out_i[i] /= denom;
    }
}

/* LMS adaptive equalizer */
void hala_comm_equalize_lms(const double *rx_r, const double *rx_i,
                             const double *desired_r, const double *desired_i,
                             double *out_r, double *out_i,
                             int n, int n_taps, double mu) {
    double *wr = (double *)calloc(n_taps, sizeof(double));
    double *wi = (double *)calloc(n_taps, sizeof(double));
    if (!wr || !wi) { free(wr); free(wi); return; }
    wr[0] = 1.0; /* Initialize center tap */
    for (int i = 0; i < n; i++) {
        /* Filter output */
        double yr = 0, yi = 0;
        for (int j = 0; j < n_taps; j++) {
            int idx = i - j;
            if (idx >= 0 && idx < n) {
                double tr, ti;
                hala_comm_cmul(wr[j], wi[j], rx_r[idx], rx_i[idx], &tr, &ti);
                yr += tr; yi += ti;
            }
        }
        out_r[i] = yr; out_i[i] = yi;
        /* Error */
        double er = 0, ei = 0;
        if (desired_r && i < n) {
            er = desired_r[i] - yr;
            ei = desired_i[i] - yi;
        }
        /* Update weights */
        for (int j = 0; j < n_taps; j++) {
            int idx = i - j;
            if (idx >= 0 && idx < n) {
                double tr, ti;
                hala_comm_cmul(er, ei, rx_r[idx], -rx_i[idx], &tr, &ti);
                wr[j] += mu * tr;
                wi[j] += mu * ti;
            }
        }
    }
    free(wr); free(wi);
}

/* Decision Feedback Equalizer */
void hala_comm_equalize_dfe(const double *rx, double *out, int n,
                             int n_ff, int n_fb, double mu) {
    double *wf = (double *)calloc(n_ff, sizeof(double));
    double *wb = (double *)calloc(n_fb, sizeof(double));
    double *decisions = (double *)calloc(n, sizeof(double));
    if (!wf||!wb||!decisions) { free(wf); free(wb); free(decisions); return; }
    wf[0] = 1.0;
    for (int i = 0; i < n; i++) {
        double y = 0;
        for (int j = 0; j < n_ff; j++) {
            int idx = i - j;
            if (idx >= 0) y += wf[j] * rx[idx];
        }
        for (int j = 0; j < n_fb; j++) {
            int idx = i - 1 - j;
            if (idx >= 0) y -= wb[j] * decisions[idx];
        }
        out[i] = y;
        decisions[i] = (y >= 0) ? 1.0 : -1.0;
        double err = decisions[i] - y;
        for (int j = 0; j < n_ff; j++) {
            int idx = i - j;
            if (idx >= 0) wf[j] += mu * err * rx[idx];
        }
        for (int j = 0; j < n_fb; j++) {
            int idx = i - 1 - j;
            if (idx >= 0) wb[j] -= mu * err * decisions[idx];
        }
    }
    free(wf); free(wb); free(decisions);
}

/* ============================================================
 *  SECTION 19: PULSE SHAPING FILTERS
 * ============================================================ */

void hala_comm_raised_cosine(double *h, int n_taps, double beta,
                              int sps, double Ts) {
    int half = n_taps / 2;
    for (int i = 0; i < n_taps; i++) {
        double t = (double)(i - half) / sps * Ts;
        if (fabs(t) < 1e-15) {
            h[i] = 1.0;
        } else if (fabs(fabs(t) - Ts/(2.0*beta)) < 1e-10 && beta > 0) {
            h[i] = (M_PI / (4.0 * Ts)) * hala_comm_sinc(1.0 / (2.0 * beta));
        } else {
            double num = hala_comm_sinc(t / Ts) * cos(M_PI * beta * t / Ts);
            double den = 1.0 - 4.0 * beta * beta * t * t / (Ts * Ts);
            if (fabs(den) < 1e-15) den = 1e-15;
            h[i] = num / den;
        }
    }
    /* Normalize */
    double sum = 0;
    for (int i = 0; i < n_taps; i++) sum += h[i] * h[i];
    sum = sqrt(sum);
    if (sum > 1e-15)
        for (int i = 0; i < n_taps; i++) h[i] /= sum;
}

void hala_comm_root_raised_cosine(double *h, int n_taps, double beta,
                                   int sps, double Ts) {
    int half = n_taps / 2;
    for (int i = 0; i < n_taps; i++) {
        double t = (double)(i - half) / sps * Ts;
        if (fabs(t) < 1e-15) {
            h[i] = (1.0 + beta * (4.0/M_PI - 1.0)) / Ts;
        } else if (fabs(fabs(t) - Ts/(4.0*beta)) < 1e-10 && beta > 0) {
            h[i] = beta / (Ts * sqrt(2.0)) *
                   ((1.0+2.0/M_PI)*sin(M_PI/(4.0*beta)) +
                    (1.0-2.0/M_PI)*cos(M_PI/(4.0*beta)));
        } else {
            double pt = M_PI * t / Ts;
            double num = sin(pt*(1.0-beta)) + 4.0*beta*t/Ts*cos(pt*(1.0+beta));
            double den = M_PI * t * (1.0 - (4.0*beta*t/Ts)*(4.0*beta*t/Ts)) / Ts;
            if (fabs(den) < 1e-15) den = 1e-15;
            h[i] = num / den;
        }
    }
    double sum = 0;
    for (int i = 0; i < n_taps; i++) sum += h[i] * h[i];
    sum = sqrt(sum);
    if (sum > 1e-15)
        for (int i = 0; i < n_taps; i++) h[i] /= sum;
}

void hala_comm_gaussian_filter(double *h, int n_taps, double bt, int sps) {
    int half = n_taps / 2;
    double alpha = sqrt(log(2.0) / 2.0) / bt;
    double sum = 0;
    for (int i = 0; i < n_taps; i++) {
        double t = (double)(i - half) / sps;
        h[i] = sqrt(M_PI) / alpha * exp(-(M_PI * t / alpha) * (M_PI * t / alpha));
        sum += h[i];
    }
    if (sum > 1e-15)
        for (int i = 0; i < n_taps; i++) h[i] /= sum;
}

/* Pulse shaping: upsample + filter */
void hala_comm_pulse_shape(const double *symbols, double *output,
                            int n_sym, const double *filter, int flen, int sps) {
    int total = n_sym * sps + flen - 1;
    /* Upsample */
    double *up = (double *)calloc(n_sym * sps, sizeof(double));
    if (!up) return;
    for (int i = 0; i < n_sym; i++) up[i * sps] = symbols[i];
    /* Convolve */
    for (int i = 0; i < total; i++) {
        output[i] = 0;
        for (int j = 0; j < flen; j++) {
            int idx = i - j;
            if (idx >= 0 && idx < n_sym * sps)
                output[i] += up[idx] * filter[j];
        }
    }
    free(up);
}

/* Matched filter */
void hala_comm_matched_filter(const double *rx, double *output,
                               int n, const double *filter, int flen) {
    /* Matched filter = time-reversed conjugate of pulse shape */
    double *mf = (double *)malloc(flen * sizeof(double));
    if (!mf) return;
    for (int i = 0; i < flen; i++) mf[i] = filter[flen - 1 - i];
    for (int i = 0; i < n; i++) {
        output[i] = 0;
        for (int j = 0; j < flen; j++) {
            int idx = i - j;
            if (idx >= 0 && idx < n)
                output[i] += rx[idx] * mf[j];
        }
    }
    free(mf);
}

/* ============================================================
 *  SECTION 20: PERFORMANCE METRICS
 * ============================================================ */

double hala_comm_ber(const int *tx, const int *rx, int n) {
    int errors = 0;
    for (int i = 0; i < n; i++) if (tx[i] != rx[i]) errors++;
    return (double)errors / n;
}

double hala_comm_ser(const int *tx_sym, const int *rx_sym, int n) {
    int errors = 0;
    for (int i = 0; i < n; i++) if (tx_sym[i] != rx_sym[i]) errors++;
    return (double)errors / n;
}

double hala_comm_evm(const double *ref_r, const double *ref_i,
                      const double *rx_r, const double *rx_i, int n) {
    double err_pow = 0, ref_pow = 0;
    for (int i = 0; i < n; i++) {
        double dr = rx_r[i] - ref_r[i], di = rx_i[i] - ref_i[i];
        err_pow += dr*dr + di*di;
        ref_pow += ref_r[i]*ref_r[i] + ref_i[i]*ref_i[i];
    }
    if (ref_pow < 1e-30) return 0.0;
    return sqrt(err_pow / ref_pow) * 100.0;
}

double hala_comm_snr_estimate(const double *signal, const double *noisy,
                               int n) {
    double sig_pow = 0, noise_pow = 0;
    for (int i = 0; i < n; i++) {
        sig_pow += signal[i] * signal[i];
        double diff = noisy[i] - signal[i];
        noise_pow += diff * diff;
    }
    if (noise_pow < 1e-30) return 100.0;
    return 10.0 * log10(sig_pow / noise_pow);
}

double hala_comm_eb_n0_to_snr(double eb_n0_db, int bits_per_sym, double code_rate) {
    return eb_n0_db + 10.0*log10(bits_per_sym * code_rate);
}

double hala_comm_snr_to_eb_n0(double snr_db, int bits_per_sym, double code_rate) {
    return snr_db - 10.0*log10(bits_per_sym * code_rate);
}

double hala_comm_capacity_awgn(double snr_db) {
    double snr = pow(10.0, snr_db / 10.0);
    return log2(1.0 + snr);
}

double hala_comm_capacity_rayleigh(double snr_db) {
    double snr = pow(10.0, snr_db / 10.0);
    /* Ergodic capacity: E[log2(1 + SNR*|h|^2)] ~ log2(1 + SNR) - log2(e)/SNR for high SNR */
    /* Use numerical integration for accuracy */
    double cap = 0;
    int N = 1000;
    for (int i = 0; i < N; i++) {
        double h2 = -log(hala_comm_rand_uniform() + 1e-30);
        cap += log2(1.0 + snr * h2);
    }
    return cap / N;
}

double hala_comm_throughput(double ber, double bandwidth, int bits_per_sym,
                             double code_rate) {
    return bandwidth * bits_per_sym * code_rate * (1.0 - ber);
}

/* ============================================================
 *  SECTION 21: THEORETICAL BER CURVES
 * ============================================================ */

double hala_comm_ber_bpsk_awgn(double eb_n0_db) {
    double eb_n0 = pow(10.0, eb_n0_db / 10.0);
    return hala_comm_qfunc(sqrt(2.0 * eb_n0));
}

double hala_comm_ber_qpsk_awgn(double eb_n0_db) {
    return hala_comm_ber_bpsk_awgn(eb_n0_db);
}

double hala_comm_ber_mpsk_awgn(double eb_n0_db, int M) {
    int k = hala_comm_log2i(M);
    double eb_n0 = pow(10.0, eb_n0_db / 10.0);
    double es_n0 = k * eb_n0;
    return (2.0 / k) * hala_comm_qfunc(sqrt(2.0 * es_n0) * sin(M_PI / M));
}

double hala_comm_ber_mqam_awgn(double eb_n0_db, int M) {
    int k = hala_comm_log2i(M);
    double eb_n0 = pow(10.0, eb_n0_db / 10.0);
    double sqrtM = sqrt((double)M);
    return (4.0 / k) * (1.0 - 1.0/sqrtM) *
           hala_comm_qfunc(sqrt(3.0 * k * eb_n0 / (M - 1)));
}

double hala_comm_ber_bpsk_rayleigh(double eb_n0_db) {
    double g = pow(10.0, eb_n0_db / 10.0);
    return 0.5 * (1.0 - sqrt(g / (1.0 + g)));
}

double hala_comm_ber_mfsk_awgn(double eb_n0_db, int M) {
    int k = hala_comm_log2i(M);
    double eb_n0 = pow(10.0, eb_n0_db / 10.0);
    /* Union bound approximation */
    return ((double)(M-1) / (2.0 * k)) *
           hala_comm_qfunc(sqrt(k * eb_n0 * log(2.0)));
}

double hala_comm_ber_dpsk_awgn(double eb_n0_db) {
    double eb_n0 = pow(10.0, eb_n0_db / 10.0);
    return 0.5 * exp(-eb_n0);
}

/* Generate BER curve data */
void hala_comm_ber_curve(double *snr_range, double *ber_values, int n_points,
                          double snr_min, double snr_max,
                          int mod_type, int M) {
    double step = (snr_max - snr_min) / (n_points - 1);
    for (int i = 0; i < n_points; i++) {
        snr_range[i] = snr_min + i * step;
        switch (mod_type) {
            case 0: ber_values[i] = hala_comm_ber_bpsk_awgn(snr_range[i]); break;
            case 1: ber_values[i] = hala_comm_ber_qpsk_awgn(snr_range[i]); break;
            case 2: ber_values[i] = hala_comm_ber_mpsk_awgn(snr_range[i], M); break;
            case 3: ber_values[i] = hala_comm_ber_mqam_awgn(snr_range[i], M); break;
            case 4: ber_values[i] = hala_comm_ber_bpsk_rayleigh(snr_range[i]); break;
            case 5: ber_values[i] = hala_comm_ber_mfsk_awgn(snr_range[i], M); break;
            case 6: ber_values[i] = hala_comm_ber_dpsk_awgn(snr_range[i]); break;
            default: ber_values[i] = hala_comm_ber_bpsk_awgn(snr_range[i]); break;
        }
    }
}

/* ============================================================
 *  SECTION 22: LINK BUDGET
 * ============================================================ */

double hala_comm_link_budget(double tx_power_dbm, double tx_gain_dbi,
                              double rx_gain_dbi, double path_loss_db,
                              double misc_loss_db) {
    return tx_power_dbm + tx_gain_dbi + rx_gain_dbi - path_loss_db - misc_loss_db;
}

double hala_comm_noise_floor(double bandwidth_hz, double noise_figure_db,
                              double temp_k) {
    double k_boltz = 1.380649e-23;
    double thermal = 10.0 * log10(k_boltz * temp_k * bandwidth_hz) + 30.0;
    return thermal + noise_figure_db;
}

double hala_comm_link_margin(double rx_power_dbm, double sensitivity_dbm) {
    return rx_power_dbm - sensitivity_dbm;
}

double hala_comm_max_range(double tx_power_dbm, double tx_gain_dbi,
                            double rx_gain_dbi, double sensitivity_dbm,
                            double freq_hz, double margin_db) {
    double c = 3e8;
    double lambda = c / freq_hz;
    double available = tx_power_dbm + tx_gain_dbi + rx_gain_dbi
                       - sensitivity_dbm - margin_db;
    /* From free-space: PL = 20*log10(4*pi*d/lambda) */
    /* d = lambda/(4*pi) * 10^(PL/20) */
    return (lambda / (4.0 * M_PI)) * pow(10.0, available / 20.0);
}

/* ============================================================
 *  SECTION 23: POWER & SIGNAL UTILITIES
 * ============================================================ */

double hala_comm_signal_power(const double *signal, int n) {
    double p = 0;
    for (int i = 0; i < n; i++) p += signal[i] * signal[i];
    return p / n;
}

double hala_comm_signal_power_complex(const double *sr, const double *si, int n) {
    double p = 0;
    for (int i = 0; i < n; i++) p += sr[i]*sr[i] + si[i]*si[i];
    return p / n;
}

double hala_comm_signal_power_dbm(const double *signal, int n, double impedance) {
    double p = hala_comm_signal_power(signal, n);
    double watts = p / impedance;
    return 10.0 * log10(watts * 1000.0);
}

double hala_comm_db_to_linear(double db) { return pow(10.0, db / 10.0); }
double hala_comm_linear_to_db(double lin) { return 10.0 * log10(lin); }
double hala_comm_dbm_to_watts(double dbm) { return pow(10.0, (dbm - 30.0) / 10.0); }
double hala_comm_watts_to_dbm(double watts) { return 10.0 * log10(watts) + 30.0; }

/* Data conversion utilities */
void hala_comm_bytes_to_bits(const unsigned char *bytes, int *bits, int n_bytes) {
    for (int i = 0; i < n_bytes; i++)
        for (int b = 0; b < 8; b++)
            bits[i*8+b] = (bytes[i] >> (7-b)) & 1;
}

void hala_comm_bits_to_bytes(const int *bits, unsigned char *bytes, int n_bits) {
    int n_bytes = (n_bits + 7) / 8;
    for (int i = 0; i < n_bytes; i++) {
        bytes[i] = 0;
        for (int b = 0; b < 8; b++) {
            int idx = i*8+b;
            if (idx < n_bits) bytes[i] |= (bits[idx] << (7-b));
        }
    }
}

/* Generate random bits */
void hala_comm_random_bits(int *bits, int n) {
    for (int i = 0; i < n; i++)
        bits[i] = (hala_comm_xorshift64() >> 32) & 1;
}

/* Scrambler (additive, LFSR-based) */
void hala_comm_scramble(const int *data, int *output, int n,
                         unsigned int seed, int poly) {
    unsigned int lfsr = seed;
    for (int i = 0; i < n; i++) {
        int fb = 0;
        unsigned int tmp = lfsr & poly;
        while (tmp) { fb ^= (tmp & 1); tmp >>= 1; }
        output[i] = data[i] ^ fb;
        lfsr = (lfsr >> 1) | (fb << 15);
    }
}

void hala_comm_descramble(const int *data, int *output, int n,
                           unsigned int seed, int poly) {
    hala_comm_scramble(data, output, n, seed, poly);
}

/* ============================================================
 *  SECTION 24: TIMING & FREQUENCY SYNCHRONIZATION
 * ============================================================ */

/* Schmidl-Cox timing synchronization */
int hala_comm_timing_sync_sc(const double *rx_r, const double *rx_i,
                              int n, int n_sub) {
    int half = n_sub / 2;
    double max_metric = -1;
    int best_idx = 0;
    for (int d = 0; d < n - n_sub; d++) {
        double pr = 0, pi_v = 0, energy = 0;
        for (int k = 0; k < half; k++) {
            double ar = rx_r[d+k], ai = rx_i[d+k];
            double br = rx_r[d+k+half], bi = rx_i[d+k+half];
            pr += ar*br + ai*bi;
            pi_v += ai*br - ar*bi;
            energy += br*br + bi*bi;
        }
        double metric = (pr*pr + pi_v*pi_v) / (energy*energy + 1e-30);
        if (metric > max_metric) { max_metric = metric; best_idx = d; }
    }
    return best_idx;
}

/* Frequency offset estimation */
double hala_comm_freq_offset_est(const double *rx_r, const double *rx_i,
                                  int n, int n_sub, double fs) {
    int half = n_sub / 2;
    double pr = 0, pi_v = 0;
    for (int k = 0; k < half; k++) {
        double ar = rx_r[k], ai = rx_i[k];
        double br = rx_r[k+half], bi = rx_i[k+half];
        pr += ar*br + ai*bi;
        pi_v += ai*br - ar*bi;
    }
    double angle = atan2(pi_v, pr);
    return angle * fs / (M_PI * n_sub);
}

/* Frequency offset correction */
void hala_comm_freq_offset_correct(const double *in_r, const double *in_i,
                                    double *out_r, double *out_i,
                                    int n, double freq_offset, double fs) {
    for (int i = 0; i < n; i++) {
        double phase = -2.0 * M_PI * freq_offset * i / fs;
        double cr = cos(phase), ci = sin(phase);
        hala_comm_cmul(in_r[i], in_i[i], cr, ci, &out_r[i], &out_i[i]);
    }
}

/* ============================================================
 *  SECTION 25: SIMULATION HELPERS
 * ============================================================ */

/* Run a complete BPSK over AWGN simulation */
double hala_comm_sim_bpsk_awgn(int n_bits, double eb_n0_db) {
    int *tx = (int *)malloc(n_bits * sizeof(int));
    double *mod_r = (double *)malloc(n_bits * sizeof(double));
    double *mod_i = (double *)calloc(n_bits, sizeof(double));
    double *rx_r = (double *)malloc(n_bits * sizeof(double));
    double *rx_i = (double *)malloc(n_bits * sizeof(double));
    int *rx_bits = (int *)malloc(n_bits * sizeof(int));
    if (!tx||!mod_r||!mod_i||!rx_r||!rx_i||!rx_bits) {
        free(tx); free(mod_r); free(mod_i); free(rx_r); free(rx_i); free(rx_bits);
        return -1;
    }
    hala_comm_random_bits(tx, n_bits);
    hala_comm_bpsk_mod(tx, mod_r, mod_i, n_bits);
    double snr_db = hala_comm_eb_n0_to_snr(eb_n0_db, 1, 1.0);
    hala_comm_awgn(mod_r, mod_i, rx_r, rx_i, n_bits, snr_db);
    hala_comm_bpsk_demod(rx_r, rx_i, rx_bits, n_bits);
    double result = hala_comm_ber(tx, rx_bits, n_bits);
    free(tx); free(mod_r); free(mod_i); free(rx_r); free(rx_i); free(rx_bits);
    return result;
}

/* Run a complete QAM over AWGN simulation */
double hala_comm_sim_qam_awgn(int n_bits, double eb_n0_db, int M) {
    int k = hala_comm_log2i(M);
    int n_sym = n_bits / k;
    int actual_bits = n_sym * k;
    int *tx = (int *)malloc(actual_bits * sizeof(int));
    double *sr = (double *)malloc(n_sym * sizeof(double));
    double *si = (double *)malloc(n_sym * sizeof(double));
    double *rr = (double *)malloc(n_sym * sizeof(double));
    double *ri = (double *)malloc(n_sym * sizeof(double));
    int *rx_bits = (int *)malloc(actual_bits * sizeof(int));
    if (!tx||!sr||!si||!rr||!ri||!rx_bits) {
        free(tx); free(sr); free(si); free(rr); free(ri); free(rx_bits);
        return -1;
    }
    hala_comm_random_bits(tx, actual_bits);
    hala_comm_qam_mod(tx, sr, si, actual_bits, M);
    double snr_db = hala_comm_eb_n0_to_snr(eb_n0_db, k, 1.0);
    hala_comm_awgn(sr, si, rr, ri, n_sym, snr_db);
    hala_comm_qam_demod(rr, ri, rx_bits, n_sym, M);
    double result = hala_comm_ber(tx, rx_bits, actual_bits);
    free(tx); free(sr); free(si); free(rr); free(ri); free(rx_bits);
    return result;
}

/* End of hala_comm.c */
