/**
 * descriptive.cpp - Descriptive statistics core implementation
 * Topic 01: Descriptive Statistics and Robust Statistics
 */
#define HALA_BUILDING
#include "hala_descriptive_stats.h"
#include "hala_stats.h"
#include "hala_special.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#include <numeric>
#include <cfloat>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ═══════════════════════════════════════════════════════════════════
 * Helper: extract array data into std::vector<double>
 * ═══════════════════════════════════════════════════════════════════ */
static std::vector<double> to_vec(const hala_array_t* x) {
    std::vector<double> v((size_t)x->size);
    for (int64_t i = 0; i < x->size; i++)
        v[(size_t)i] = hala_array_get_f64(x, i);
    return v;
}

static double log_base(double val, int base) {
    switch (base) {
        case 2:  return std::log2(val);
        case 10: return std::log10(val);
        default: return std::log(val);   /* base==0 => natural log */
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * 1. Geometric mean: exp(mean(log(x)))
 * ═══════════════════════════════════════════════════════════════════ */
double hala_geometric_mean(const hala_array_t* x) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;
    double log_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        if (v <= 0.0) return NAN;  /* geometric mean requires positive values */
        log_sum += std::log(v);
    }
    return std::exp(log_sum / (double)n);
}

/* ═══════════════════════════════════════════════════════════════════
 * 2. Harmonic mean: n / sum(1/x)
 * ═══════════════════════════════════════════════════════════════════ */
double hala_harmonic_mean(const hala_array_t* x) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;
    double inv_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        if (v == 0.0) return 0.0;  /* zero element => harmonic mean is 0 */
        inv_sum += 1.0 / v;
    }
    if (std::fabs(inv_sum) < 1e-300) return NAN;
    return (double)n / inv_sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * 3. Trimmed mean
 * ═══════════════════════════════════════════════════════════════════ */
double hala_trimmed_mean(const hala_array_t* x, double trim) {
    if (!x || x->size == 0) return NAN;
    if (trim < 0.0 || trim >= 0.5) return NAN;
    int64_t n = x->size;
    std::vector<double> v = to_vec(x);
    std::sort(v.begin(), v.end());

    int64_t cut = (int64_t)std::floor(trim * n);
    int64_t lo = cut;
    int64_t hi = n - cut;
    if (hi <= lo) return NAN;

    double sum = 0.0;
    for (int64_t i = lo; i < hi; i++)
        sum += v[(size_t)i];
    return sum / (double)(hi - lo);
}

/* ═══════════════════════════════════════════════════════════════════
 * 4. Winsorized mean
 * ═══════════════════════════════════════════════════════════════════ */
double hala_winsorized_mean(const hala_array_t* x, double trim) {
    if (!x || x->size == 0) return NAN;
    if (trim < 0.0 || trim >= 0.5) return NAN;
    int64_t n = x->size;
    std::vector<double> v = to_vec(x);
    std::sort(v.begin(), v.end());

    int64_t cut = (int64_t)std::floor(trim * n);
    double lo_val = v[(size_t)cut];
    double hi_val = v[(size_t)(n - 1 - cut)];

    double sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        if (v[(size_t)i] < lo_val)
            sum += lo_val;
        else if (v[(size_t)i] > hi_val)
            sum += hi_val;
        else
            sum += v[(size_t)i];
    }
    return sum / (double)n;
}

/* ═══════════════════════════════════════════════════════════════════
 * 5. Weighted mean: sum(w*x) / sum(w)
 * ═══════════════════════════════════════════════════════════════════ */
double hala_weighted_mean(const hala_array_t* x, const hala_array_t* weights) {
    if (!x || !weights || x->size == 0) return NAN;
    if (x->size != weights->size) return NAN;
    int64_t n = x->size;
    double wsum = 0.0, wxsum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double w = hala_array_get_f64(weights, i);
        double v = hala_array_get_f64(x, i);
        wsum += w;
        wxsum += w * v;
    }
    if (std::fabs(wsum) < 1e-300) return NAN;
    return wxsum / wsum;
}

/* ═══════════════════════════════════════════════════════════════════
 * 6. Weighted variance with ddof
 * ═══════════════════════════════════════════════════════════════════ */
double hala_weighted_var(const hala_array_t* x, const hala_array_t* weights, int ddof) {
    if (!x || !weights || x->size == 0) return NAN;
    if (x->size != weights->size) return NAN;
    int64_t n = x->size;

    /* Compute weighted mean first */
    double wsum = 0.0, wxsum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double w = hala_array_get_f64(weights, i);
        wsum += w;
        wxsum += w * hala_array_get_f64(x, i);
    }
    if (std::fabs(wsum) < 1e-300) return NAN;
    double wmean = wxsum / wsum;

    /* Weighted sum of squared deviations */
    double wss = 0.0;
    double w2sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double w = hala_array_get_f64(weights, i);
        double d = hala_array_get_f64(x, i) - wmean;
        wss += w * d * d;
        w2sum += w * w;
    }

    /*
     * Reliability weights (frequency-style) correction:
     * var = sum(w*(x-mu)^2) / (sum(w) - ddof * sum(w^2)/sum(w))
     */
    double denom = wsum - (double)ddof * (w2sum / wsum);
    if (denom <= 0.0) return NAN;
    return wss / denom;
}

/* ═══════════════════════════════════════════════════════════════════
 * 7. Mode (histogram-based for continuous data)
 * ═══════════════════════════════════════════════════════════════════ */
double hala_mode(const hala_array_t* x) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;
    if (n == 1) return hala_array_get_f64(x, 0);

    std::vector<double> v = to_vec(x);
    std::sort(v.begin(), v.end());

    double vmin = v.front();
    double vmax = v.back();

    /* If all values are the same */
    if (vmax - vmin < 1e-300) return vmin;

    /* Sturges' rule: k = ceil(1 + log2(n)) */
    int nbins = (int)std::ceil(1.0 + std::log2((double)n));
    if (nbins < 1) nbins = 1;

    double bin_width = (vmax - vmin) / (double)nbins;
    std::vector<int64_t> counts((size_t)nbins, 0);

    for (int64_t i = 0; i < n; i++) {
        int bin = (int)((v[(size_t)i] - vmin) / bin_width);
        if (bin >= nbins) bin = nbins - 1;  /* clamp last edge */
        counts[(size_t)bin]++;
    }

    /* Find bin with highest count */
    int best_bin = 0;
    int64_t best_count = counts[0];
    for (int b = 1; b < nbins; b++) {
        if (counts[(size_t)b] > best_count) {
            best_count = counts[(size_t)b];
            best_bin = b;
        }
    }

    /* Return center of the most frequent bin */
    return vmin + ((double)best_bin + 0.5) * bin_width;
}


/* ═══════════════════════════════════════════════════════════════════
 * 8. Shannon entropy
 * ═══════════════════════════════════════════════════════════════════ */
double hala_entropy(const hala_array_t* x, int base) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;

    /* Normalize to probability distribution */
    double total = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        if (v < 0.0) return NAN;  /* probabilities must be non-negative */
        total += v;
    }
    if (total < 1e-300) return NAN;

    double H = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double p = hala_array_get_f64(x, i) / total;
        if (p > 1e-300)
            H -= p * log_base(p, base);
    }
    return H;
}

/* ═══════════════════════════════════════════════════════════════════
 * 9. Cross-entropy: -sum(p * log(q))
 * ═══════════════════════════════════════════════════════════════════ */
double hala_cross_entropy(const hala_array_t* p, const hala_array_t* q, int base) {
    if (!p || !q || p->size == 0) return NAN;
    if (p->size != q->size) return NAN;
    int64_t n = p->size;

    /* Normalize both distributions */
    double p_total = 0.0, q_total = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double pv = hala_array_get_f64(p, i);
        double qv = hala_array_get_f64(q, i);
        if (pv < 0.0 || qv < 0.0) return NAN;
        p_total += pv;
        q_total += qv;
    }
    if (p_total < 1e-300 || q_total < 1e-300) return NAN;

    double H = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double pi = hala_array_get_f64(p, i) / p_total;
        double qi = hala_array_get_f64(q, i) / q_total;
        if (pi > 1e-300) {
            if (qi < 1e-300) return INFINITY;  /* log(0) with nonzero p */
            H -= pi * log_base(qi, base);
        }
    }
    return H;
}

/* ═══════════════════════════════════════════════════════════════════
 * 10. KL divergence: sum(p * log(p/q))
 * ═══════════════════════════════════════════════════════════════════ */
double hala_kl_divergence(const hala_array_t* p, const hala_array_t* q, int base) {
    if (!p || !q || p->size == 0) return NAN;
    if (p->size != q->size) return NAN;
    int64_t n = p->size;

    /* Normalize both distributions */
    double p_total = 0.0, q_total = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double pv = hala_array_get_f64(p, i);
        double qv = hala_array_get_f64(q, i);
        if (pv < 0.0 || qv < 0.0) return NAN;
        p_total += pv;
        q_total += qv;
    }
    if (p_total < 1e-300 || q_total < 1e-300) return NAN;

    double kl = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double pi = hala_array_get_f64(p, i) / p_total;
        double qi = hala_array_get_f64(q, i) / q_total;
        if (pi > 1e-300) {
            if (qi < 1e-300) return INFINITY;  /* p>0 but q=0 => infinite divergence */
            kl += pi * log_base(pi / qi, base);
        }
    }
    return kl;
}

/* ═══════════════════════════════════════════════════════════════════
 * 11. Mutual information from joint probability matrix
 * ═══════════════════════════════════════════════════════════════════ */
double hala_mutual_information(const hala_array_t* joint_prob, int base) {
    if (!joint_prob || joint_prob->ndim != 2) return NAN;
    int64_t m = joint_prob->shape[0];
    int64_t n = joint_prob->shape[1];
    if (m == 0 || n == 0) return NAN;

    /* Compute marginals */
    std::vector<double> p_x((size_t)m, 0.0);
    std::vector<double> p_y((size_t)n, 0.0);
    double total = 0.0;

    for (int64_t i = 0; i < m; i++) {
        for (int64_t j = 0; j < n; j++) {
            double pij = hala_array_get_f64(joint_prob, i * n + j);
            if (pij < 0.0) return NAN;
            p_x[(size_t)i] += pij;
            p_y[(size_t)j] += pij;
            total += pij;
        }
    }

    if (total < 1e-300) return NAN;

    /* Normalize */
    for (int64_t i = 0; i < m; i++) p_x[(size_t)i] /= total;
    for (int64_t j = 0; j < n; j++) p_y[(size_t)j] /= total;

    /* MI = sum_ij p(i,j) * log( p(i,j) / (p(i)*p(j)) ) */
    double mi = 0.0;
    for (int64_t i = 0; i < m; i++) {
        for (int64_t j = 0; j < n; j++) {
            double pij = hala_array_get_f64(joint_prob, i * n + j) / total;
            if (pij > 1e-300 && p_x[(size_t)i] > 1e-300 && p_y[(size_t)j] > 1e-300) {
                mi += pij * log_base(pij / (p_x[(size_t)i] * p_y[(size_t)j]), base);
            }
        }
    }
    return mi;
}

/* ═══════════════════════════════════════════════════════════════════
 * 12. Order statistics: k-th smallest element (0-based), O(n) average
 * ═══════════════════════════════════════════════════════════════════ */
double hala_order_statistics(const hala_array_t* x, int64_t k) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;
    if (k < 0 || k >= n) return NAN;

    std::vector<double> v = to_vec(x);
    std::nth_element(v.begin(), v.begin() + k, v.end());
    return v[(size_t)k];
}


/* ═══════════════════════════════════════════════════════════════════
 * 13. Rank: 5 methods (average/min/max/dense/ordinal)
 * ═══════════════════════════════════════════════════════════════════ */
hala_array_t* hala_rank(const hala_array_t* x, int method) {
    if (!x || x->size == 0) return NULL;
    if (method < 0 || method > 4) return NULL;
    int64_t n = x->size;

    /* Build index-value pairs and sort by value */
    struct iv { int64_t idx; double val; };
    std::vector<iv> pairs((size_t)n);
    for (int64_t i = 0; i < n; i++) {
        pairs[(size_t)i].idx = i;
        pairs[(size_t)i].val = hala_array_get_f64(x, i);
    }
    std::sort(pairs.begin(), pairs.end(),
              [](const iv& a, const iv& b) { return a.val < b.val; });

    int64_t shape[] = { n };
    hala_array_t* out = hala_array_zeros(1, shape, HALA_F64);
    if (!out) return NULL;

    /* method: 0=average, 1=min, 2=max, 3=dense, 4=ordinal */
    if (method == 4) {
        /* ordinal: each element gets a unique rank in sort order */
        for (int64_t i = 0; i < n; i++)
            hala_array_set_f64(out, pairs[(size_t)i].idx, (double)(i + 1));
    } else if (method == 3) {
        /* dense: tied values get the same rank, next distinct value gets rank+1 */
        int64_t dense_rank = 1;
        hala_array_set_f64(out, pairs[0].idx, (double)dense_rank);
        for (int64_t i = 1; i < n; i++) {
            if (pairs[(size_t)i].val != pairs[(size_t)(i - 1)].val)
                dense_rank++;
            hala_array_set_f64(out, pairs[(size_t)i].idx, (double)dense_rank);
        }
    } else {
        /* average / min / max: process groups of ties */
        int64_t i = 0;
        while (i < n) {
            int64_t j = i;
            /* Find end of tie group */
            while (j < n && pairs[(size_t)j].val == pairs[(size_t)i].val)
                j++;
            /* Ranks for this group: i+1 .. j (1-based) */
            double rank_val;
            if (method == 0) {
                /* average */
                rank_val = ((double)(i + 1) + (double)j) / 2.0;
            } else if (method == 1) {
                /* min */
                rank_val = (double)(i + 1);
            } else {
                /* max (method == 2) */
                rank_val = (double)j;
            }
            for (int64_t k = i; k < j; k++)
                hala_array_set_f64(out, pairs[(size_t)k].idx, rank_val);
            i = j;
        }
    }
    return out;
}

/* ═══════════════════════════════════════════════════════════════════
 * 14. Quantile: 5 interpolation methods
 * ═══════════════════════════════════════════════════════════════════ */
double hala_quantile(const hala_array_t* x, double p, int interp) {
    if (!x || x->size == 0) return NAN;
    if (p < 0.0 || p > 1.0) return NAN;
    if (interp < 0 || interp > 4) return NAN;
    int64_t n = x->size;

    std::vector<double> v = to_vec(x);
    std::sort(v.begin(), v.end());

    if (n == 1) return v[0];

    /* Virtual index (0-based) */
    double idx = p * (double)(n - 1);
    int64_t lo = (int64_t)std::floor(idx);
    int64_t hi = (int64_t)std::ceil(idx);
    if (lo < 0) lo = 0;
    if (hi >= n) hi = n - 1;
    double frac = idx - (double)lo;

    switch (interp) {
        case 0: /* linear */
            return v[(size_t)lo] + frac * (v[(size_t)hi] - v[(size_t)lo]);
        case 1: /* lower */
            return v[(size_t)lo];
        case 2: /* higher */
            return v[(size_t)hi];
        case 3: /* midpoint */
            return (v[(size_t)lo] + v[(size_t)hi]) / 2.0;
        case 4: /* nearest */
            return (frac < 0.5) ? v[(size_t)lo] :
                   (frac > 0.5) ? v[(size_t)hi] :
                   /* tie: pick even index */
                   ((lo % 2 == 0) ? v[(size_t)lo] : v[(size_t)hi]);
        default:
            return NAN;
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Helper: MAD (median absolute deviation) - used by summary
 * ═══════════════════════════════════════════════════════════════════ */
static double compute_mad(const std::vector<double>& sorted_data, double median_val) {
    int64_t n = (int64_t)sorted_data.size();
    std::vector<double> abs_dev((size_t)n);
    for (int64_t i = 0; i < n; i++)
        abs_dev[(size_t)i] = std::fabs(sorted_data[(size_t)i] - median_val);
    std::sort(abs_dev.begin(), abs_dev.end());
    if (n % 2 == 1)
        return abs_dev[(size_t)(n / 2)];
    else
        return (abs_dev[(size_t)(n / 2 - 1)] + abs_dev[(size_t)(n / 2)]) / 2.0;
}

/* ═══════════════════════════════════════════════════════════════════
 * Helper: AAD (average absolute deviation)
 * ═══════════════════════════════════════════════════════════════════ */
static double compute_aad(const std::vector<double>& data, double mean_val) {
    double sum = 0.0;
    for (size_t i = 0; i < data.size(); i++)
        sum += std::fabs(data[i] - mean_val);
    return sum / (double)data.size();
}


/* ===================================================================
 * 15. hala_stat_summary_compute - Full statistical summary
 * =================================================================== */
hala_stat_summary_t hala_stat_summary_compute(const hala_array_t* x) {
    hala_stat_summary_t s;
    std::memset(&s, 0, sizeof(s));

    if (!x || x->size == 0) {
        s.mean = NAN; s.variance = NAN; s.std_dev = NAN; s.std_err = NAN;
        s.min = NAN; s.max = NAN; s.range = NAN; s.median = NAN;
        s.q1 = NAN; s.q3 = NAN; s.iqr = NAN;
        s.skewness = NAN; s.kurtosis = NAN; s.cv = NAN;
        s.geometric_mean = NAN; s.harmonic_mean = NAN;
        s.trimmed_mean = NAN; s.winsorized_mean = NAN;
        s.mad = NAN; s.aad = NAN;
        return s;
    }

    int64_t n = x->size;
    s.count = n;
    s.missing_count = 0;

    /* Extract and sort data */
    std::vector<double> v = to_vec(x);
    std::vector<double> sorted = v;
    std::sort(sorted.begin(), sorted.end());

    /* Basic statistics */
    s.min = sorted.front();
    s.max = sorted.back();
    s.range = s.max - s.min;

    /* Mean via Kahan summation for stability */
    double sum = 0.0, comp = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double y = v[(size_t)i] - comp;
        double t = sum + y;
        comp = (t - sum) - y;
        sum = t;
    }
    s.mean = sum / (double)n;

    /* Variance (ddof=1) */
    double m2 = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = v[(size_t)i] - s.mean;
        m2 += d * d;
    }
    s.variance = (n > 1) ? m2 / (double)(n - 1) : 0.0;
    s.std_dev = std::sqrt(s.variance);
    s.std_err = (n > 0) ? s.std_dev / std::sqrt((double)n) : 0.0;

    /* Median */
    if (n % 2 == 1)
        s.median = sorted[(size_t)(n / 2)];
    else
        s.median = (sorted[(size_t)(n / 2 - 1)] + sorted[(size_t)(n / 2)]) / 2.0;

    /* Quartiles via linear interpolation */
    {
        double idx_q1 = 0.25 * (double)(n - 1);
        int64_t lo1 = (int64_t)std::floor(idx_q1);
        int64_t hi1 = lo1 + 1;
        if (hi1 >= n) hi1 = n - 1;
        double f1 = idx_q1 - (double)lo1;
        s.q1 = sorted[(size_t)lo1] + f1 * (sorted[(size_t)hi1] - sorted[(size_t)lo1]);

        double idx_q3 = 0.75 * (double)(n - 1);
        int64_t lo3 = (int64_t)std::floor(idx_q3);
        int64_t hi3 = lo3 + 1;
        if (hi3 >= n) hi3 = n - 1;
        double f3 = idx_q3 - (double)lo3;
        s.q3 = sorted[(size_t)lo3] + f3 * (sorted[(size_t)hi3] - sorted[(size_t)lo3]);
    }
    s.iqr = s.q3 - s.q1;

    /* Skewness and kurtosis (population-style, matching hala_skewness/kurtosis) */
    {
        double pm2 = 0.0, m3 = 0.0, m4 = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double d = v[(size_t)i] - s.mean;
            double d2 = d * d;
            pm2 += d2;
            m3 += d2 * d;
            m4 += d2 * d2;
        }
        pm2 /= (double)n;
        m3 /= (double)n;
        m4 /= (double)n;
        double sd_pop = std::sqrt(pm2);
        s.skewness = (sd_pop > 1e-30) ? m3 / (sd_pop * sd_pop * sd_pop) : 0.0;
        s.kurtosis = (pm2 > 1e-30) ? m4 / (pm2 * pm2) - 3.0 : 0.0;
    }

    /* Coefficient of variation */
    s.cv = (std::fabs(s.mean) > 1e-300) ? s.std_dev / std::fabs(s.mean) : NAN;

    /* Geometric mean */
    s.geometric_mean = hala_geometric_mean(x);

    /* Harmonic mean */
    s.harmonic_mean = hala_harmonic_mean(x);

    /* 5% trimmed mean */
    s.trimmed_mean = hala_trimmed_mean(x, 0.05);

    /* 5% winsorized mean */
    s.winsorized_mean = hala_winsorized_mean(x, 0.05);

    /* MAD */
    s.mad = compute_mad(sorted, s.median);

    /* AAD */
    s.aad = compute_aad(v, s.mean);

    return s;
}

/* ===================================================================
 * 16. hala_stat_summary_weighted - Weighted statistical summary
 * =================================================================== */
hala_stat_summary_t hala_stat_summary_weighted(
    const hala_array_t* x, const hala_array_t* weights)
{
    hala_stat_summary_t s;
    std::memset(&s, 0, sizeof(s));

    if (!x || !weights || x->size == 0 || x->size != weights->size) {
        s.mean = NAN; s.variance = NAN; s.std_dev = NAN; s.std_err = NAN;
        s.min = NAN; s.max = NAN; s.range = NAN; s.median = NAN;
        s.q1 = NAN; s.q3 = NAN; s.iqr = NAN;
        s.skewness = NAN; s.kurtosis = NAN; s.cv = NAN;
        s.geometric_mean = NAN; s.harmonic_mean = NAN;
        s.trimmed_mean = NAN; s.winsorized_mean = NAN;
        s.mad = NAN; s.aad = NAN;
        return s;
    }

    int64_t n = x->size;
    s.count = n;
    s.missing_count = 0;

    std::vector<double> v = to_vec(x);
    std::vector<double> w((size_t)n);
    double wsum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        w[(size_t)i] = hala_array_get_f64(weights, i);
        wsum += w[(size_t)i];
    }
    if (std::fabs(wsum) < 1e-300) {
        s.mean = NAN; s.variance = NAN; s.std_dev = NAN; s.std_err = NAN;
        s.min = NAN; s.max = NAN; s.range = NAN; s.median = NAN;
        s.q1 = NAN; s.q3 = NAN; s.iqr = NAN;
        s.skewness = NAN; s.kurtosis = NAN; s.cv = NAN;
        s.geometric_mean = NAN; s.harmonic_mean = NAN;
        s.trimmed_mean = NAN; s.winsorized_mean = NAN;
        s.mad = NAN; s.aad = NAN;
        return s;
    }

    /* Weighted mean */
    double wmean = 0.0;
    for (int64_t i = 0; i < n; i++)
        wmean += w[(size_t)i] * v[(size_t)i];
    wmean /= wsum;
    s.mean = wmean;

    /* Weighted variance (Bessel-corrected via reliability weights) */
    double w2sum = 0.0;
    double wvar = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = v[(size_t)i] - wmean;
        wvar += w[(size_t)i] * d * d;
        w2sum += w[(size_t)i] * w[(size_t)i];
    }
    double var_denom = wsum - w2sum / wsum;
    s.variance = (var_denom > 1e-300) ? wvar / var_denom : 0.0;
    s.std_dev = std::sqrt(s.variance);
    /* Effective sample size for std_err */
    double n_eff = (wsum * wsum) / w2sum;
    s.std_err = (n_eff > 0.0) ? s.std_dev / std::sqrt(n_eff) : 0.0;

    /* Sort by value, carrying weights along */
    struct vw { double val; double wt; };
    std::vector<vw> sorted((size_t)n);
    for (int64_t i = 0; i < n; i++) {
        sorted[(size_t)i].val = v[(size_t)i];
        sorted[(size_t)i].wt = w[(size_t)i];
    }
    std::sort(sorted.begin(), sorted.end(),
              [](const vw& a, const vw& b) { return a.val < b.val; });

    std::vector<vw> positive_sorted;
    positive_sorted.reserve((size_t)n);
    double positive_weight_sum = 0.0;
    for (const vw& item : sorted) {
        if (item.wt > 0.0) {
            positive_sorted.push_back(item);
            positive_weight_sum += item.wt;
        }
    }
    if (positive_sorted.empty() || positive_weight_sum <= 1e-300) {
        s.mean = NAN; s.variance = NAN; s.std_dev = NAN; s.std_err = NAN;
        s.min = NAN; s.max = NAN; s.range = NAN; s.median = NAN;
        s.q1 = NAN; s.q3 = NAN; s.iqr = NAN;
        s.skewness = NAN; s.kurtosis = NAN; s.cv = NAN;
        s.geometric_mean = NAN; s.harmonic_mean = NAN;
        s.trimmed_mean = NAN; s.winsorized_mean = NAN;
        s.mad = NAN; s.aad = NAN;
        return s;
    }

    s.min = positive_sorted.front().val;
    s.max = positive_sorted.back().val;
    s.range = s.max - s.min;

    /* Center cumulative-weight knots so uniform weights reduce to the same
     * linear-percentile grid as the unweighted implementation. */
    auto weighted_quantile_from_sorted = [&](const std::vector<vw>& entries, double p) -> double {
        if (entries.size() == 1) return entries.front().val;
        if (p <= 0.0) return entries.front().val;
        if (p >= 1.0) return entries.back().val;

        std::vector<double> knots;
        knots.reserve(entries.size());
        double cumulative = 0.0;
        for (const vw& item : entries) {
            cumulative += item.wt;
            knots.push_back(cumulative - 0.5 * item.wt);
        }

        double left = knots.front();
        double right = knots.back();
        if (right - left <= 1e-300) {
            return positive_sorted.back().val;
        }

        double target = left + p * (right - left);
        auto upper = std::lower_bound(knots.begin(), knots.end(), target);
        size_t index = (size_t)(upper - knots.begin());
        if (index == 0) return entries.front().val;
        if (index >= entries.size()) return entries.back().val;

        double previous = knots[index - 1];
        double current = knots[index];
        if (current - previous <= 1e-300) return entries[index].val;
        double frac = (target - previous) / (current - previous);
        return entries[index - 1].val
             + frac * (entries[index].val - entries[index - 1].val);
    };

    s.median = weighted_quantile_from_sorted(positive_sorted, 0.5);
    s.q1 = weighted_quantile_from_sorted(positive_sorted, 0.25);
    s.q3 = weighted_quantile_from_sorted(positive_sorted, 0.75);
    s.iqr = s.q3 - s.q1;

    /* Weighted skewness and kurtosis */
    {
        double wm2 = 0.0, wm3 = 0.0, wm4 = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double d = v[(size_t)i] - wmean;
            double d2 = d * d;
            wm2 += w[(size_t)i] * d2;
            wm3 += w[(size_t)i] * d2 * d;
            wm4 += w[(size_t)i] * d2 * d2;
        }
        wm2 /= wsum;
        wm3 /= wsum;
        wm4 /= wsum;
        double sd = std::sqrt(wm2);
        s.skewness = (sd > 1e-30) ? wm3 / (sd * sd * sd) : 0.0;
        s.kurtosis = (wm2 > 1e-30) ? wm4 / (wm2 * wm2) - 3.0 : 0.0;
    }

    s.cv = (std::fabs(s.mean) > 1e-300) ? s.std_dev / std::fabs(s.mean) : NAN;

    /* Descriptive helpers should ignore zero-weight observations. */
    {
        double log_sum = 0.0;
        double inv_sum = 0.0;
        bool geometric_ok = true;
        bool saw_zero = false;
        for (const vw& item : positive_sorted) {
            if (item.val <= 0.0) {
                geometric_ok = false;
            } else {
                log_sum += item.wt * std::log(item.val);
            }
            if (item.val == 0.0) {
                saw_zero = true;
            } else {
                inv_sum += item.wt / item.val;
            }
        }
        s.geometric_mean = geometric_ok
            ? std::exp(log_sum / positive_weight_sum)
            : NAN;
        s.harmonic_mean = saw_zero
            ? 0.0
            : ((std::fabs(inv_sum) < 1e-300)
                ? NAN
                : positive_weight_sum / inv_sum);

        std::vector<double> trimmed_weights;
        trimmed_weights.reserve(positive_sorted.size());
        for (const vw& item : positive_sorted)
            trimmed_weights.push_back(item.wt);
        auto trim_tails = [&](double tail_weight) {
            double remaining = tail_weight;
            for (size_t i = 0; i < trimmed_weights.size() && remaining > 1e-300; i++) {
                double removed = std::min(trimmed_weights[i], remaining);
                trimmed_weights[i] -= removed;
                remaining -= removed;
            }
            remaining = tail_weight;
            for (size_t i = trimmed_weights.size(); i-- > 0 && remaining > 1e-300;) {
                double removed = std::min(trimmed_weights[i], remaining);
                trimmed_weights[i] -= removed;
                remaining -= removed;
            }
        };
        trim_tails(0.05 * positive_weight_sum);
        double trimmed_sum = 0.0;
        double trimmed_weight_sum = 0.0;
        for (size_t i = 0; i < positive_sorted.size(); i++) {
            trimmed_sum += positive_sorted[i].val * trimmed_weights[i];
            trimmed_weight_sum += trimmed_weights[i];
        }
        s.trimmed_mean = (trimmed_weight_sum > 1e-300)
            ? trimmed_sum / trimmed_weight_sum
            : NAN;

        double lo_val = weighted_quantile_from_sorted(positive_sorted, 0.05);
        double hi_val = weighted_quantile_from_sorted(positive_sorted, 0.95);
        double winsorized_sum = 0.0;
        for (const vw& item : positive_sorted) {
            double value = item.val;
            if (value < lo_val)
                winsorized_sum += item.wt * lo_val;
            else if (value > hi_val)
                winsorized_sum += item.wt * hi_val;
            else
                winsorized_sum += item.wt * value;
        }
        s.winsorized_mean = winsorized_sum / positive_weight_sum;
    }

    /* MAD using weighted median of absolute deviations */
    {
        std::vector<vw> deviations;
        deviations.reserve(positive_sorted.size());
        for (const vw& item : positive_sorted) {
            vw entry = { std::fabs(item.val - s.median), item.wt };
            deviations.push_back(entry);
        }
        std::sort(
            deviations.begin(),
            deviations.end(),
            [](const vw& a, const vw& b) { return a.val < b.val; }
        );
        s.mad = weighted_quantile_from_sorted(deviations, 0.5);

        /* Weighted AAD */
        double aad_sum = 0.0;
        for (const vw& item : positive_sorted)
            aad_sum += item.wt * std::fabs(item.val - wmean);
        s.aad = aad_sum / positive_weight_sum;
    }

    return s;
}

} /* extern "C" */
