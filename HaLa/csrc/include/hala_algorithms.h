/**
 * HaLa Phase 8 — Migrated algorithm headers
 *
 * Master header that includes all Phase 8 C algorithm libraries.
 * These replace Python algorithm implementations with native C.
 */

#ifndef HALA_ALGORITHMS_H
#define HALA_ALGORITHMS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════
 *  Image Filters
 * ══════════════════════════════════════════════════════════════ */
void hala_image_filter_gaussian(const double* src, double* dst, int w, int h, double sigma);
void hala_image_filter_median(const double* src, double* dst, int w, int h, int ksize);
void hala_image_filter_bilateral(const double* src, double* dst, int w, int h, double sigma_s, double sigma_r);
void hala_image_filter_sobel(const double* src, double* gx, double* gy, double* mag, int w, int h);
void hala_image_filter_canny(const double* src, uint8_t* dst, int w, int h, double low, double high);
void hala_image_filter_histogram_eq(const double* src, double* dst, int w, int h);
void hala_image_filter_clahe(const double* src, double* dst, int w, int h, int tile_w, int tile_h, double clip_limit);
void hala_image_filter_tv_denoise(const double* src, double* dst, int w, int h, double lambda, int iters);
void hala_image_filter_nlmeans(const double* src, double* dst, int w, int h, int patch, int search, double sigma);
void hala_image_filter_guided(const double* src, const double* guide, double* dst, int w, int h, int r, double eps);
void hala_image_filter_unsharp(const double* src, double* dst, int w, int h, double sigma, double amount);
void hala_image_filter_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Image Segmentation
 * ══════════════════════════════════════════════════════════════ */
double hala_image_seg_otsu(const double* img, int w, int h);
void hala_image_seg_adaptive_threshold(const double* img, uint8_t* out, int w, int h, int block, double c);
void hala_image_seg_watershed(const double* img, int* labels, int w, int h);
void hala_image_seg_kmeans(const double* img, int* labels, int w, int h, int k, int max_iter);
void hala_image_seg_meanshift(const double* img, int* labels, int w, int h, double spatial_r, double color_r);
void hala_image_seg_slic(const double* img, int* labels, int w, int h, int n_segments, double compactness);
void hala_image_seg_connected_components(const uint8_t* binary, int* labels, int w, int h, int connectivity);
void hala_image_seg_chan_vese(const double* img, double* phi, int w, int h, int iters, double mu, double lambda1, double lambda2);
void hala_image_seg_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Image Transforms
 * ══════════════════════════════════════════════════════════════ */
void hala_image_transform_resize_bilinear(const double* src, double* dst, int sw, int sh, int dw, int dh);
void hala_image_transform_resize_bicubic(const double* src, double* dst, int sw, int sh, int dw, int dh);
void hala_image_transform_rotate(const double* src, double* dst, int w, int h, double angle);
void hala_image_transform_affine(const double* src, double* dst, int sw, int sh, int dw, int dh, const double M[6]);
void hala_image_transform_perspective(const double* src, double* dst, int sw, int sh, int dw, int dh, const double H[9]);
void hala_image_transform_distance(const uint8_t* binary, double* dist, int w, int h);
void hala_image_transform_integral(const double* src, double* dst, int w, int h);
void hala_image_transform_rgb2gray(const double* rgb, double* gray, int w, int h);
void hala_image_transform_rgb2hsv(const double* rgb, double* hsv, int w, int h);
void hala_image_transform_rgb2lab(const double* rgb, double* lab, int w, int h);
void hala_image_transform_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Image Morphology
 * ══════════════════════════════════════════════════════════════ */
void hala_image_morph_erode(const uint8_t* src, uint8_t* dst, int w, int h, const uint8_t* se, int sw, int sh);
void hala_image_morph_dilate(const uint8_t* src, uint8_t* dst, int w, int h, const uint8_t* se, int sw, int sh);
void hala_image_morph_open(const uint8_t* src, uint8_t* dst, int w, int h, const uint8_t* se, int sw, int sh);
void hala_image_morph_close(const uint8_t* src, uint8_t* dst, int w, int h, const uint8_t* se, int sw, int sh);
void hala_image_morph_skeleton(const uint8_t* src, uint8_t* dst, int w, int h);
void hala_image_morph_fill_holes(const uint8_t* src, uint8_t* dst, int w, int h);
void hala_image_morph_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Image Features
 * ══════════════════════════════════════════════════════════════ */
typedef struct { int x, y; float response; float scale; float orientation; } HalaKeypoint;
int hala_image_feature_harris(const double* img, int w, int h, HalaKeypoint* out, int max_pts, double k, double thresh);
int hala_image_feature_fast(const double* img, int w, int h, HalaKeypoint* out, int max_pts, double thresh);
void hala_image_feature_hog(const double* img, int w, int h, double* desc, int cell_size, int n_bins);
void hala_image_feature_lbp(const double* img, int w, int h, uint8_t* out);
void hala_image_feature_hough_lines(const uint8_t* edges, int w, int h, double* rho, double* theta, int* count, int max_lines, int thresh);
void hala_image_feature_hu_moments(const double* img, int w, int h, double hu[7]);
void hala_image_feature_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Numeric Advanced
 * ══════════════════════════════════════════════════════════════ */
double hala_numeric_integrate_monte_carlo(double (*f)(const double*, int), const double* lo, const double* hi, int dim, int n_samples);
void hala_numeric_cubic_spline(const double* x, const double* y, int n, const double* xi, double* yi, int ni);
void hala_numeric_lagrange_interp(const double* x, const double* y, int n, const double* xi, double* yi, int ni);
void hala_numeric_eigenvalues_qr(const double* A, double* eigenvalues, int n, int max_iter);
void hala_numeric_svd(const double* A, double* U, double* S, double* Vt, int m, int n);
void hala_numeric_adv_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Optimization Advanced
 * ══════════════════════════════════════════════════════════════ */
typedef double (*HalaObjFunc)(const double* x, int n, void* data);
typedef void (*HalaGradFunc)(const double* x, double* grad, int n, void* data);
int hala_optim_nelder_mead(HalaObjFunc f, double* x, int n, void* data, double tol, int max_iter);
int hala_optim_bfgs(HalaObjFunc f, HalaGradFunc g, double* x, int n, void* data, double tol, int max_iter);
int hala_optim_lbfgs(HalaObjFunc f, HalaGradFunc g, double* x, int n, void* data, int m, double tol, int max_iter);
int hala_optim_simulated_annealing(HalaObjFunc f, double* x, int n, void* data, double T0, double alpha, int max_iter);
int hala_optim_differential_evolution(HalaObjFunc f, double* x, int n, void* data, const double* lo, const double* hi, int pop_size, int max_gen);
int hala_optim_levenberg_marquardt(void (*residual)(const double*, double*, int, int, void*), double* x, int n, int m, void* data, double tol, int max_iter);
void hala_optim_adv_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Statistics Advanced
 * ══════════════════════════════════════════════════════════════ */
double hala_stats_normal_pdf(double x, double mu, double sigma);
double hala_stats_normal_cdf(double x, double mu, double sigma);
double hala_stats_normal_quantile(double p, double mu, double sigma);
void hala_stats_linear_regression(const double* x, const double* y, int n, double* slope, double* intercept, double* r_squared);
void hala_stats_multiple_regression(const double* X, const double* y, double* beta, int n, int p);
double hala_stats_ttest_1sample(const double* x, int n, double mu0);
double hala_stats_ttest_2sample(const double* x, int nx, const double* y, int ny);
void hala_stats_bootstrap(const double* x, int n, double (*stat)(const double*, int), double* ci_lo, double* ci_hi, int n_boot);
void hala_stats_kde(const double* x, int n, const double* xi, double* density, int ni, double bandwidth);
void hala_stats_adv_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Signal Advanced
 * ══════════════════════════════════════════════════════════════ */
void hala_signal_lms(const double* x, const double* d, double* w, double* y, int n, int order, double mu);
void hala_signal_rls(const double* x, const double* d, double* w, double* y, int n, int order, double lambda);
void hala_signal_stft(const double* x, int n, double* out_real, double* out_imag, int fft_size, int hop, int win_size);
void hala_signal_mfcc(const double* x, int n, double* mfcc, int n_mfcc, int n_fft, int hop, int sr);
void hala_signal_hilbert(const double* x, double* env, double* phase, int n);
void hala_signal_emd(const double* x, double* imfs, int n, int max_imfs, int* n_imfs);
void hala_signal_peak_detect(const double* x, int n, int* peaks, int* n_peaks, double min_height, int min_distance);
void hala_signal_resample(const double* x, int n_in, double* y, int n_out);
void hala_signal_adv_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Machine Learning
 * ══════════════════════════════════════════════════════════════ */
void hala_ml_kmeans(const double* X, int* labels, double* centers, int n, int d, int k, int max_iter);
void hala_ml_knn_classify(const double* X_train, const int* y_train, int n_train, const double* X_test, int* y_pred, int n_test, int d, int k);
void hala_ml_linear_regression(const double* X, const double* y, double* w, int n, int d);
void hala_ml_logistic_regression(const double* X, const int* y, double* w, int n, int d, double lr, int max_iter);
void hala_ml_decision_tree_fit(const double* X, const int* y, int n, int d, int max_depth, void* tree);
void hala_ml_pca(const double* X, double* components, double* explained, int n, int d, int k);
void hala_ml_dbscan(const double* X, int* labels, int n, int d, double eps, int min_pts);
void hala_ml_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Symbolic Math
 * ══════════════════════════════════════════════════════════════ */
typedef struct HalaExpr HalaExpr;
HalaExpr* hala_sym_number(double val);
HalaExpr* hala_sym_variable(const char* name);
HalaExpr* hala_sym_add(HalaExpr* a, HalaExpr* b);
HalaExpr* hala_sym_mul(HalaExpr* a, HalaExpr* b);
HalaExpr* hala_sym_pow(HalaExpr* base, HalaExpr* exp);
HalaExpr* hala_sym_sin(HalaExpr* x);
HalaExpr* hala_sym_cos(HalaExpr* x);
HalaExpr* hala_sym_exp(HalaExpr* x);
HalaExpr* hala_sym_log(HalaExpr* x);
HalaExpr* hala_sym_diff(HalaExpr* expr, const char* var);
HalaExpr* hala_sym_simplify(HalaExpr* expr);
double hala_sym_eval(HalaExpr* expr, const char** vars, const double* vals, int n_vars);
int hala_sym_to_string(HalaExpr* expr, char* buf, int buf_size);
void hala_sym_free_all(void);
void hala_symbolic_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Deep Learning
 * ══════════════════════════════════════════════════════════════ */
typedef struct HalaTensor HalaTensor;
HalaTensor* hala_dl_tensor_create(const int* shape, int ndim);
void hala_dl_tensor_free(HalaTensor* t);
void hala_dl_gemm(const double* A, const double* B, double* C, int M, int N, int K);
void hala_dl_relu(const double* x, double* y, int n);
void hala_dl_sigmoid(const double* x, double* y, int n);
void hala_dl_softmax(const double* x, double* y, int n);
void hala_dl_cross_entropy(const double* pred, const int* target, double* loss, int n, int classes);
void hala_dl_conv2d(const double* input, const double* kernel, double* output, int iw, int ih, int ic, int kw, int kh, int oc, int stride, int pad);
void hala_dl_batchnorm(const double* x, double* y, const double* gamma, const double* beta, int n, int c);
void hala_dl_adam_step(double* params, const double* grads, double* m, double* v, int n, double lr, double beta1, double beta2, double eps, int t);
void hala_dl_run_tests(void);

/* ══════════════════════════════════════════════════════════════
 *  Domain modules (comm, control, robotics, physics, geometry)
 * ══════════════════════════════════════════════════════════════ */
/* Communications */
void hala_comm_bpsk_mod(const uint8_t* bits, double* symbols, int n);
void hala_comm_bpsk_demod(const double* symbols, uint8_t* bits, int n);
void hala_comm_qpsk_mod(const uint8_t* bits, double* I, double* Q, int n);
uint32_t hala_comm_crc32(const uint8_t* data, int n);
void hala_comm_awgn(double* signal, int n, double snr_db);

/* Control */
void hala_control_step_response(const double* num, int n_num, const double* den, int n_den, double* t, double* y, int n_pts, double dt);
void hala_control_pid(double kp, double ki, double kd, const double* error, double* output, int n, double dt);
void hala_control_bode(const double* num, int n_num, const double* den, int n_den, const double* freq, double* mag_db, double* phase_deg, int n_freq);

/* Robotics */
void hala_robot_fk_2link(double l1, double l2, double q1, double q2, double* x, double* y);
void hala_robot_ik_2link(double l1, double l2, double x, double y, double* q1, double* q2);
void hala_robot_jacobian_2link(double l1, double l2, double q1, double q2, double J[4]);

/* Physics */
void hala_phys_nbody(double* pos, double* vel, const double* mass, int n, double dt, int steps, double G);
void hala_phys_spring_mass(double m, double k, double c, double x0, double v0, double* t, double* x, int n, double dt);

/* Geometry */
void hala_geom_convex_hull(const double* px, const double* py, int n, int* hull_indices, int* hull_size);
int hala_geom_point_in_polygon(double px, double py, const double* poly_x, const double* poly_y, int n);
int hala_geom_line_intersect(double x1, double y1, double x2, double y2, double x3, double y3, double x4, double y4, double* ix, double* iy);

void hala_domains_run_tests(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ALGORITHMS_H */
