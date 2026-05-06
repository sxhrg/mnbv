//! Classical Machine Learning Algorithms for HaLa
//! Self-contained implementation using only std as dependency.

const std = @import("std");
const Allocator = std.mem.Allocator;
const math = std.math;

// ============================================================================
// Helpers
// ============================================================================

/// Simple xorshift64 RNG for bootstrap sampling and initialization.
pub const SimpleRng = struct {
    state: u64,

    pub fn init(seed: u64) SimpleRng {
        return .{ .state = if (seed == 0) 0x853c49e6748fea9b else seed };
    }

    pub fn next(self: *SimpleRng) u64 {
        var x = self.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        self.state = x;
        return x;
    }

    /// Returns a float in [0, 1).
    pub fn float64(self: *SimpleRng) f64 {
        return @as(f64, @floatFromInt(self.next() >> 11)) / @as(f64, @floatFromInt(@as(u64, 1) << 53));
    }

    /// Returns an integer in [0, max).
    pub fn intRange(self: *SimpleRng, max: usize) usize {
        return @intCast(self.next() % @as(u64, @intCast(max)));
    }
};

/// Euclidean (L2) distance between two vectors.
pub fn euclideanDist(a: []const f64, b: []const f64, n: usize) f64 {
    var sum: f64 = 0.0;
    for (0..n) |i| {
        const d = a[i] - b[i];
        sum += d * d;
    }
    return @sqrt(sum);
}

/// Index of minimum value.
pub fn argmin(data: []const f64, n: usize) usize {
    var best: usize = 0;
    var best_val: f64 = data[0];
    for (1..n) |i| {
        if (data[i] < best_val) {
            best_val = data[i];
            best = i;
        }
    }
    return best;
}

/// Index of maximum value.
pub fn argmax(data: []const f64, n: usize) usize {
    var best: usize = 0;
    var best_val: f64 = data[0];
    for (1..n) |i| {
        if (data[i] > best_val) {
            best_val = data[i];
            best = i;
        }
    }
    return best;
}

/// Gaussian elimination solver: solves Ax = b for x. A is n x n (row-major), b is length n.
/// A and b are modified in place.
pub fn gaussElim(A: []f64, b: []f64, n: usize, x: []f64) void {
    for (0..n) |col| {
        var max_row = col;
        var max_val = @abs(A[col * n + col]);
        for ((col + 1)..n) |row| {
            const v = @abs(A[row * n + col]);
            if (v > max_val) {
                max_val = v;
                max_row = row;
            }
        }
        if (max_row != col) {
            for (0..n) |j| {
                const tmp = A[col * n + j];
                A[col * n + j] = A[max_row * n + j];
                A[max_row * n + j] = tmp;
            }
            const tmp = b[col];
            b[col] = b[max_row];
            b[max_row] = tmp;
        }
        for ((col + 1)..n) |row| {
            if (@abs(A[col * n + col]) < 1e-12) continue;
            const factor = A[row * n + col] / A[col * n + col];
            for (col..n) |j| {
                A[row * n + j] -= factor * A[col * n + j];
            }
            b[row] -= factor * b[col];
        }
    }
    var i_: usize = n;
    while (i_ > 0) {
        i_ -= 1;
        var sum: f64 = b[i_];
        for ((i_ + 1)..n) |j| {
            sum -= A[i_ * n + j] * x[j];
        }
        x[i_] = if (@abs(A[i_ * n + i_]) < 1e-12) 0.0 else sum / A[i_ * n + i_];
    }
}

// ============================================================================
// Preprocessing
// ============================================================================

/// Standardize features to zero mean and unit variance.
pub fn standardize(X: []const f64, n: usize, d: usize, out: []f64, means_out: []f64, stds_out: []f64) void {
    for (0..d) |j| {
        var sum: f64 = 0.0;
        for (0..n) |i| sum += X[i * d + j];
        means_out[j] = sum / @as(f64, @floatFromInt(n));
    }
    for (0..d) |j| {
        var sum: f64 = 0.0;
        for (0..n) |i| {
            const diff = X[i * d + j] - means_out[j];
            sum += diff * diff;
        }
        stds_out[j] = @sqrt(sum / @as(f64, @floatFromInt(n)));
        if (stds_out[j] < 1e-12) stds_out[j] = 1.0;
    }
    for (0..n) |i| {
        for (0..d) |j| {
            out[i * d + j] = (X[i * d + j] - means_out[j]) / stds_out[j];
        }
    }
}

/// L2 normalize each row.
pub fn l2Normalize(X: []const f64, n: usize, d: usize, out: []f64) void {
    for (0..n) |i| {
        var norm: f64 = 0.0;
        for (0..d) |j| norm += X[i * d + j] * X[i * d + j];
        norm = @sqrt(norm);
        if (norm < 1e-12) norm = 1.0;
        for (0..d) |j| out[i * d + j] = X[i * d + j] / norm;
    }
}

/// Min-max scale features to [0, 1].
pub fn minMaxScale(X: []const f64, n: usize, d: usize, out: []f64) void {
    for (0..d) |j| {
        var mn: f64 = X[j];
        var mx: f64 = X[j];
        for (1..n) |i| {
            const v = X[i * d + j];
            if (v < mn) mn = v;
            if (v > mx) mx = v;
        }
        const range = if ((mx - mn) < 1e-12) 1.0 else (mx - mn);
        for (0..n) |i| out[i * d + j] = (X[i * d + j] - mn) / range;
    }
}

// ============================================================================
// Metrics
// ============================================================================

/// Classification accuracy.
pub fn accuracy(y_true: []const f64, y_pred: []const f64, n: usize) f64 {
    var correct: usize = 0;
    for (0..n) |i| {
        if (@as(i64, @intFromFloat(@round(y_true[i]))) == @as(i64, @intFromFloat(@round(y_pred[i])))) {
            correct += 1;
        }
    }
    return @as(f64, @floatFromInt(correct)) / @as(f64, @floatFromInt(n));
}

/// Mean squared error.
pub fn meanSquaredError(y_true: []const f64, y_pred: []const f64, n: usize) f64 {
    var sum: f64 = 0.0;
    for (0..n) |i| {
        const d = y_true[i] - y_pred[i];
        sum += d * d;
    }
    return sum / @as(f64, @floatFromInt(n));
}

/// R-squared (coefficient of determination).
pub fn r2Score(y_true: []const f64, y_pred: []const f64, n: usize) f64 {
    var mean_y: f64 = 0.0;
    for (0..n) |i| mean_y += y_true[i];
    mean_y /= @as(f64, @floatFromInt(n));
    var ss_res: f64 = 0.0;
    var ss_tot: f64 = 0.0;
    for (0..n) |i| {
        const r = y_true[i] - y_pred[i];
        const t = y_true[i] - mean_y;
        ss_res += r * r;
        ss_tot += t * t;
    }
    if (ss_tot < 1e-12) return 1.0;
    return 1.0 - ss_res / ss_tot;
}

/// Confusion matrix: out is n_classes x n_classes (row-major).
pub fn confusionMatrix(y_true: []const f64, y_pred: []const f64, n: usize, n_classes: usize, out: []f64) void {
    for (0..n_classes * n_classes) |i| out[i] = 0.0;
    for (0..n) |i| {
        const t: usize = @intFromFloat(@round(y_true[i]));
        const p: usize = @intFromFloat(@round(y_pred[i]));
        if (t < n_classes and p < n_classes) {
            out[t * n_classes + p] += 1.0;
        }
    }
}

// ============================================================================
// Supervised Learning
// ============================================================================

/// Linear Regression via OLS (normal equations with Gaussian elimination).
pub const LinearRegression = struct {
    weights: []f64,
    bias: f64,
    allocator: Allocator,

    pub fn fit(allocator: Allocator, X: []const f64, y: []const f64, n_samples: usize, n_features: usize) !LinearRegression {
        const p = n_features + 1;
        const ata = try allocator.alloc(f64, p * p);
        defer allocator.free(ata);
        const atb = try allocator.alloc(f64, p);
        defer allocator.free(atb);

        for (0..p) |i| {
            for (0..p) |j| {
                var sum: f64 = 0.0;
                for (0..n_samples) |s| {
                    const xi = if (i < n_features) X[s * n_features + i] else 1.0;
                    const xj = if (j < n_features) X[s * n_features + j] else 1.0;
                    sum += xi * xj;
                }
                ata[i * p + j] = sum;
            }
        }
        for (0..p) |i| {
            var sum: f64 = 0.0;
            for (0..n_samples) |s| {
                const xi = if (i < n_features) X[s * n_features + i] else 1.0;
                sum += xi * y[s];
            }
            atb[i] = sum;
        }

        const solution = try allocator.alloc(f64, p);
        defer allocator.free(solution);
        gaussElim(ata, atb, p, solution);

        const weights = try allocator.alloc(f64, n_features);
        for (0..n_features) |i| weights[i] = solution[i];
        const bias = solution[n_features];

        return LinearRegression{
            .weights = weights,
            .bias = bias,
            .allocator = allocator,
        };
    }

    pub fn predict(self: *const LinearRegression, X: []const f64, n_samples: usize, out: []f64) void {
        const nf = self.weights.len;
        for (0..n_samples) |i| {
            var sum: f64 = self.bias;
            for (0..nf) |j| sum += self.weights[j] * X[i * nf + j];
            out[i] = sum;
        }
    }

    pub fn deinit(self: *LinearRegression) void {
        self.allocator.free(self.weights);
    }
};

/// Logistic Regression (binary) via gradient descent.
pub const LogisticRegression = struct {
    weights: []f64,
    bias: f64,
    allocator: Allocator,

    fn sigmoid(x: f64) f64 {
        if (x > 500.0) return 1.0;
        if (x < -500.0) return 0.0;
        return 1.0 / (1.0 + @exp(-x));
    }

    pub fn fit(allocator: Allocator, X: []const f64, y: []const f64, n_samples: usize, n_features: usize, lr: f64, n_iters: usize) !LogisticRegression {
        const weights = try allocator.alloc(f64, n_features);
        for (0..n_features) |i| weights[i] = 0.0;
        var bias: f64 = 0.0;

        const grad_w = try allocator.alloc(f64, n_features);
        defer allocator.free(grad_w);
        const n_f: f64 = @floatFromInt(n_samples);

        for (0..n_iters) |_| {
            for (0..n_features) |j| grad_w[j] = 0.0;
            var grad_b: f64 = 0.0;

            for (0..n_samples) |i| {
                var z: f64 = bias;
                for (0..n_features) |j| z += weights[j] * X[i * n_features + j];
                const pred = sigmoid(z);
                const err = pred - y[i];
                for (0..n_features) |j| grad_w[j] += err * X[i * n_features + j];
                grad_b += err;
            }

            for (0..n_features) |j| weights[j] -= lr * grad_w[j] / n_f;
            bias -= lr * grad_b / n_f;
        }

        return LogisticRegression{
            .weights = weights,
            .bias = bias,
            .allocator = allocator,
        };
    }

    pub fn predictProba(self: *const LogisticRegression, X: []const f64, n_samples: usize, out: []f64) void {
        const nf = self.weights.len;
        for (0..n_samples) |i| {
            var z: f64 = self.bias;
            for (0..nf) |j| z += self.weights[j] * X[i * nf + j];
            out[i] = sigmoid(z);
        }
    }

    pub fn predict(self: *const LogisticRegression, X: []const f64, n_samples: usize, out: []f64) void {
        const nf = self.weights.len;
        for (0..n_samples) |i| {
            var z: f64 = self.bias;
            for (0..nf) |j| z += self.weights[j] * X[i * nf + j];
            out[i] = if (sigmoid(z) >= 0.5) 1.0 else 0.0;
        }
    }

    pub fn deinit(self: *LogisticRegression) void {
        self.allocator.free(self.weights);
    }
};

/// K-Nearest Neighbors classifier.
pub const KNN = struct {
    X_train: []const f64,
    y_train: []const f64,
    n_train: usize,
    n_features: usize,
    k: usize,

    pub fn init(X: []const f64, y: []const f64, n_samples: usize, n_features: usize, k: usize) KNN {
        return KNN{
            .X_train = X,
            .y_train = y,
            .n_train = n_samples,
            .n_features = n_features,
            .k = k,
        };
    }

    pub fn predict(self: *const KNN, allocator: Allocator, X: []const f64, n_samples: usize, out: []f64) !void {
        const dists = try allocator.alloc(f64, self.n_train);
        defer allocator.free(dists);
        const indices = try allocator.alloc(usize, self.n_train);
        defer allocator.free(indices);

        for (0..n_samples) |i| {
            for (0..self.n_train) |j| {
                dists[j] = euclideanDist(
                    X[i * self.n_features ..],
                    self.X_train[j * self.n_features ..],
                    self.n_features,
                );
                indices[j] = j;
            }
            // Partial sort: find k smallest
            for (0..self.k) |ki| {
                var min_idx = ki;
                for ((ki + 1)..self.n_train) |j| {
                    if (dists[indices[j]] < dists[indices[min_idx]]) min_idx = j;
                }
                const tmp = indices[ki];
                indices[ki] = indices[min_idx];
                indices[min_idx] = tmp;
            }
            // Majority vote among k nearest
            var max_label: i64 = 0;
            for (0..self.k) |ki| {
                const l = @as(i64, @intFromFloat(self.y_train[indices[ki]]));
                if (l > max_label) max_label = l;
            }
            const n_classes: usize = @intCast(max_label + 1);
            // Simple vote counting (max 256 classes)
            var votes: [256]f64 = undefined;
            for (0..n_classes) |c| votes[c] = 0.0;
            for (0..self.k) |ki| {
                const c: usize = @intFromFloat(self.y_train[indices[ki]]);
                if (c < 256) votes[c] += 1.0;
            }
            out[i] = @floatFromInt(argmax(&votes, n_classes));
        }
    }
};

// ============================================================================
// Unsupervised Learning
// ============================================================================

/// K-Means clustering.
pub const KMeans = struct {
    centroids: []f64,
    n_clusters: usize,
    n_features: usize,
    allocator: Allocator,

    pub fn fit(allocator: Allocator, X: []const f64, n_samples: usize, n_features: usize, n_clusters: usize, max_iters: usize, seed: u64) !KMeans {
        var rng = SimpleRng.init(seed);
        const centroids = try allocator.alloc(f64, n_clusters * n_features);
        const new_centroids = try allocator.alloc(f64, n_clusters * n_features);
        defer allocator.free(new_centroids);
        const counts = try allocator.alloc(f64, n_clusters);
        defer allocator.free(counts);
        const dists = try allocator.alloc(f64, n_clusters);
        defer allocator.free(dists);

        // Initialize centroids randomly from data points
        for (0..n_clusters) |ci| {
            const idx = rng.intRange(n_samples);
            for (0..n_features) |j| centroids[ci * n_features + j] = X[idx * n_features + j];
        }

        for (0..max_iters) |_| {
            for (0..n_clusters * n_features) |i| new_centroids[i] = 0.0;
            for (0..n_clusters) |i| counts[i] = 0.0;

            for (0..n_samples) |i| {
                for (0..n_clusters) |ci| {
                    dists[ci] = euclideanDist(X[i * n_features ..], centroids[ci * n_features ..], n_features);
                }
                const best = argmin(dists, n_clusters);
                counts[best] += 1.0;
                for (0..n_features) |j| new_centroids[best * n_features + j] += X[i * n_features + j];
            }

            var converged = true;
            for (0..n_clusters) |ci| {
                if (counts[ci] > 0.0) {
                    for (0..n_features) |j| {
                        new_centroids[ci * n_features + j] /= counts[ci];
                        if (@abs(new_centroids[ci * n_features + j] - centroids[ci * n_features + j]) > 1e-8) {
                            converged = false;
                        }
                        centroids[ci * n_features + j] = new_centroids[ci * n_features + j];
                    }
                }
            }
            if (converged) break;
        }

        return KMeans{
            .centroids = centroids,
            .n_clusters = n_clusters,
            .n_features = n_features,
            .allocator = allocator,
        };
    }

    pub fn predict(self: *const KMeans, allocator: Allocator, X: []const f64, n_samples: usize, out: []f64) !void {
        const dists = try allocator.alloc(f64, self.n_clusters);
        defer allocator.free(dists);
        for (0..n_samples) |i| {
            for (0..self.n_clusters) |ci| {
                dists[ci] = euclideanDist(X[i * self.n_features ..], self.centroids[ci * self.n_features ..], self.n_features);
            }
            out[i] = @floatFromInt(argmin(dists, self.n_clusters));
        }
    }

    pub fn deinit(self: *KMeans) void {
        self.allocator.free(self.centroids);
    }
};

// ============================================================================
// Decision Tree (Classification, single feature threshold splits)
// ============================================================================

pub const DecisionTree = struct {
    const max_nodes: usize = 4095;

    feature: [max_nodes]usize,
    threshold: [max_nodes]f64,
    left: [max_nodes]usize,
    right: [max_nodes]usize,
    value: [max_nodes]f64,
    is_leaf: [max_nodes]bool,
    node_count: usize,
    max_depth: usize,

    pub fn init(max_depth: usize) DecisionTree {
        var tree: DecisionTree = undefined;
        tree.node_count = 0;
        tree.max_depth = max_depth;
        for (0..max_nodes) |i| {
            tree.is_leaf[i] = true;
            tree.left[i] = 0;
            tree.right[i] = 0;
            tree.value[i] = 0.0;
            tree.feature[i] = 0;
            tree.threshold[i] = 0.0;
        }
        return tree;
    }

    fn gini(y: []const f64, indices: []const usize, n: usize) f64 {
        if (n == 0) return 0.0;
        var max_label: i64 = 0;
        for (0..n) |i| {
            const l = @as(i64, @intFromFloat(y[indices[i]]));
            if (l > max_label) max_label = l;
        }
        const n_classes: usize = @intCast(max_label + 1);
        var impurity: f64 = 1.0;
        for (0..n_classes) |cl| {
            var count: f64 = 0.0;
            for (0..n) |i| {
                if (@as(usize, @intFromFloat(y[indices[i]])) == cl) count += 1.0;
            }
            const p = count / @as(f64, @floatFromInt(n));
            impurity -= p * p;
        }
        return impurity;
    }

    fn majorityClass(y: []const f64, indices: []const usize, n: usize) f64 {
        if (n == 0) return 0.0;
        var max_label: i64 = 0;
        for (0..n) |i| {
            const l = @as(i64, @intFromFloat(y[indices[i]]));
            if (l > max_label) max_label = l;
        }
        const n_classes: usize = @intCast(max_label + 1);
        var best_class: usize = 0;
        var best_count: f64 = 0.0;
        for (0..n_classes) |cl| {
            var count: f64 = 0.0;
            for (0..n) |i| {
                if (@as(usize, @intFromFloat(y[indices[i]])) == cl) count += 1.0;
            }
            if (count > best_count) {
                best_count = count;
                best_class = cl;
            }
        }
        return @floatFromInt(best_class);
    }

    pub fn fit(self: *DecisionTree, X: []const f64, y: []const f64, n_samples: usize, n_features: usize, allocator: Allocator) !void {
        const indices = try allocator.alloc(usize, n_samples);
        defer allocator.free(indices);
        for (0..n_samples) |i| indices[i] = i;
        self.node_count = 0;
        try self.buildNode(X, y, n_features, indices, n_samples, 0, allocator);
    }

    fn buildNode(self: *DecisionTree, X: []const f64, y: []const f64, n_features: usize, indices: []usize, n: usize, depth: usize, allocator: Allocator) !void {
        const node_id = self.node_count;
        self.node_count += 1;
        if (self.node_count >= max_nodes) {
            self.is_leaf[node_id] = true;
            self.value[node_id] = majorityClass(y, indices, n);
            return;
        }

        if (depth >= self.max_depth or n <= 1 or gini(y, indices, n) < 1e-10) {
            self.is_leaf[node_id] = true;
            self.value[node_id] = majorityClass(y, indices, n);
            return;
        }

        var best_feat: usize = 0;
        var best_thresh: f64 = 0.0;
        var best_gain: f64 = -1.0;
        const parent_gini = gini(y, indices, n);
        const n_f: f64 = @floatFromInt(n);

        for (0..n_features) |feat| {
            for (0..n) |si| {
                const thresh = X[indices[si] * n_features + feat];
                var left_count: usize = 0;
                var right_count: usize = 0;
                for (0..n) |sj| {
                    if (X[indices[sj] * n_features + feat] <= thresh) {
                        left_count += 1;
                    } else {
                        right_count += 1;
                    }
                }
                if (left_count == 0 or right_count == 0) continue;

                const left_idx = allocator.alloc(usize, left_count) catch return;
                defer allocator.free(left_idx);
                const right_idx = allocator.alloc(usize, right_count) catch return;
                defer allocator.free(right_idx);
                var li: usize = 0;
                var ri: usize = 0;
                for (0..n) |sj| {
                    if (X[indices[sj] * n_features + feat] <= thresh) {
                        left_idx[li] = indices[sj];
                        li += 1;
                    } else {
                        right_idx[ri] = indices[sj];
                        ri += 1;
                    }
                }
                const lg = gini(y, left_idx, left_count);
                const rg = gini(y, right_idx, right_count);
                const lf: f64 = @floatFromInt(left_count);
                const rf: f64 = @floatFromInt(right_count);
                const weighted = (lf / n_f) * lg + (rf / n_f) * rg;
                const gain = parent_gini - weighted;
                if (gain > best_gain) {
                    best_gain = gain;
                    best_feat = feat;
                    best_thresh = thresh;
                }
            }
        }

        if (best_gain <= 0.0) {
            self.is_leaf[node_id] = true;
            self.value[node_id] = majorityClass(y, indices, n);
            return;
        }

        self.is_leaf[node_id] = false;
        self.feature[node_id] = best_feat;
        self.threshold[node_id] = best_thresh;

        var left_count: usize = 0;
        for (0..n) |i| {
            if (X[indices[i] * n_features + best_feat] <= best_thresh) left_count += 1;
        }
        const left_idx = try allocator.alloc(usize, left_count);
        defer allocator.free(left_idx);
        const right_idx = try allocator.alloc(usize, n - left_count);
        defer allocator.free(right_idx);
        var li: usize = 0;
        var ri: usize = 0;
        for (0..n) |i| {
            if (X[indices[i] * n_features + best_feat] <= best_thresh) {
                left_idx[li] = indices[i];
                li += 1;
            } else {
                right_idx[ri] = indices[i];
                ri += 1;
            }
        }

        self.left[node_id] = self.node_count;
        try self.buildNode(X, y, n_features, left_idx, left_count, depth + 1, allocator);
        self.right[node_id] = self.node_count;
        try self.buildNode(X, y, n_features, right_idx, n - left_count, depth + 1, allocator);
    }

    pub fn predictOne(self: *const DecisionTree, x: []const f64) f64 {
        var node: usize = 0;
        while (!self.is_leaf[node]) {
            if (x[self.feature[node]] <= self.threshold[node]) {
                node = self.left[node];
            } else {
                node = self.right[node];
            }
        }
        return self.value[node];
    }

    pub fn predict(self: *const DecisionTree, X: []const f64, n_samples: usize, n_features: usize, out: []f64) void {
        for (0..n_samples) |i| {
            out[i] = self.predictOne(X[i * n_features .. (i + 1) * n_features]);
        }
    }
};

// ============================================================================
// Random Forest (ensemble of Decision Trees with bootstrap sampling)
// ============================================================================

pub const RandomForest = struct {
    const max_trees: usize = 64;

    trees: [max_trees]DecisionTree,
    n_trees: usize,

    pub fn fit(allocator: Allocator, X: []const f64, y: []const f64, n_samples: usize, n_features: usize, n_trees: usize, max_depth: usize, seed: u64) !RandomForest {
        var forest: RandomForest = undefined;
        forest.n_trees = @min(n_trees, max_trees);
        var rng = SimpleRng.init(seed);

        const boot_X = try allocator.alloc(f64, n_samples * n_features);
        defer allocator.free(boot_X);
        const boot_y = try allocator.alloc(f64, n_samples);
        defer allocator.free(boot_y);

        for (0..forest.n_trees) |t| {
            // Bootstrap sample
            for (0..n_samples) |i| {
                const idx = rng.intRange(n_samples);
                for (0..n_features) |j| boot_X[i * n_features + j] = X[idx * n_features + j];
                boot_y[i] = y[idx];
            }
            forest.trees[t] = DecisionTree.init(max_depth);
            try forest.trees[t].fit(boot_X, boot_y, n_samples, n_features, allocator);
        }

        return forest;
    }

    pub fn predict(self: *const RandomForest, X: []const f64, n_samples: usize, n_features: usize, out: []f64) void {
        for (0..n_samples) |i| {
            var votes: [256]f64 = undefined;
            for (0..256) |v| votes[v] = 0.0;
            for (0..self.n_trees) |t| {
                const pred: usize = @intFromFloat(self.trees[t].predictOne(X[i * n_features .. (i + 1) * n_features]));
                if (pred < 256) votes[pred] += 1.0;
            }
            // Find max vote
            var best: usize = 0;
            var best_v: f64 = votes[0];
            for (1..256) |v| {
                if (votes[v] > best_v) {
                    best_v = votes[v];
                    best = v;
                }
            }
            out[i] = @floatFromInt(best);
        }
    }
};

// ============================================================================
// Naive Bayes (Gaussian)
// ============================================================================

pub const GaussianNB = struct {
    means: []f64,      // n_classes * n_features
    variances: []f64,  // n_classes * n_features
    priors: []f64,     // n_classes
    n_classes: usize,
    n_features: usize,
    allocator: Allocator,

    pub fn fit(allocator: Allocator, X: []const f64, y: []const f64, n_samples: usize, n_features: usize) !GaussianNB {
        var max_label: i64 = 0;
        for (0..n_samples) |i| {
            const l = @as(i64, @intFromFloat(y[i]));
            if (l > max_label) max_label = l;
        }
        const n_classes: usize = @intCast(max_label + 1);

        const means = try allocator.alloc(f64, n_classes * n_features);
        const variances = try allocator.alloc(f64, n_classes * n_features);
        const priors = try allocator.alloc(f64, n_classes);
        const counts = try allocator.alloc(f64, n_classes);
        defer allocator.free(counts);

        for (0..n_classes * n_features) |i| { means[i] = 0.0; variances[i] = 0.0; }
        for (0..n_classes) |i| { priors[i] = 0.0; counts[i] = 0.0; }

        // Compute means
        for (0..n_samples) |i| {
            const cl: usize = @intFromFloat(y[i]);
            counts[cl] += 1.0;
            for (0..n_features) |j| means[cl * n_features + j] += X[i * n_features + j];
        }
        for (0..n_classes) |cl| {
            if (counts[cl] > 0.0) {
                for (0..n_features) |j| means[cl * n_features + j] /= counts[cl];
            }
            priors[cl] = counts[cl] / @as(f64, @floatFromInt(n_samples));
        }

        // Compute variances
        for (0..n_samples) |i| {
            const cl: usize = @intFromFloat(y[i]);
            for (0..n_features) |j| {
                const diff = X[i * n_features + j] - means[cl * n_features + j];
                variances[cl * n_features + j] += diff * diff;
            }
        }
        for (0..n_classes) |cl| {
            if (counts[cl] > 0.0) {
                for (0..n_features) |j| {
                    variances[cl * n_features + j] /= counts[cl];
                    if (variances[cl * n_features + j] < 1e-9) variances[cl * n_features + j] = 1e-9;
                }
            }
        }

        return GaussianNB{
            .means = means,
            .variances = variances,
            .priors = priors,
            .n_classes = n_classes,
            .n_features = n_features,
            .allocator = allocator,
        };
    }

    pub fn predict(self: *const GaussianNB, X: []const f64, n_samples: usize, out: []f64) void {
        for (0..n_samples) |i| {
            var best_class: usize = 0;
            var best_log_prob: f64 = -math.floatMax(f64);
            for (0..self.n_classes) |cl| {
                var log_prob: f64 = @log(self.priors[cl] + 1e-300);
                for (0..self.n_features) |j| {
                    const mu = self.means[cl * self.n_features + j];
                    const v = self.variances[cl * self.n_features + j];
                    const x = X[i * self.n_features + j];
                    const diff = x - mu;
                    log_prob += -0.5 * @log(2.0 * math.pi * v) - (diff * diff) / (2.0 * v);
                }
                if (log_prob > best_log_prob) {
                    best_log_prob = log_prob;
                    best_class = cl;
                }
            }
            out[i] = @floatFromInt(best_class);
        }
    }

    pub fn deinit(self: *GaussianNB) void {
        self.allocator.free(self.means);
        self.allocator.free(self.variances);
        self.allocator.free(self.priors);
    }
};

// ============================================================================
// Silhouette Score
// ============================================================================

/// Silhouette score for clustering quality evaluation.
pub fn silhouetteScore(X: []const f64, labels: []const f64, n: usize, d: usize) f64 {
    if (n <= 1) return 0.0;
    var max_label: i64 = 0;
    for (0..n) |i| {
        const li = @as(i64, @intFromFloat(labels[i]));
        if (li > max_label) max_label = li;
    }
    const n_clusters: usize = @intCast(max_label + 1);
    var total: f64 = 0.0;
    var count: usize = 0;
    for (0..n) |i| {
        const li = @as(i64, @intFromFloat(labels[i]));
        if (li < 0) continue;
        var a_sum: f64 = 0.0;
        var a_count: usize = 0;
        for (0..n) |j| {
            if (i == j) continue;
            const lj = @as(i64, @intFromFloat(labels[j]));
            if (lj == li) {
                a_sum += euclideanDist(X[i * d ..], X[j * d ..], d);
                a_count += 1;
            }
        }
        const a_i = if (a_count > 0) a_sum / @as(f64, @floatFromInt(a_count)) else 0.0;
        var min_b: f64 = math.floatMax(f64);
        for (0..n_clusters) |cl| {
            const ci = @as(i64, @intCast(cl));
            if (ci == li) continue;
            var b_sum: f64 = 0.0;
            var b_count: usize = 0;
            for (0..n) |j| {
                if (@as(i64, @intFromFloat(labels[j])) == ci) {
                    b_sum += euclideanDist(X[i * d ..], X[j * d ..], d);
                    b_count += 1;
                }
            }
            if (b_count > 0) {
                const avg = b_sum / @as(f64, @floatFromInt(b_count));
                if (avg < min_b) min_b = avg;
            }
        }
        const max_ab = @max(a_i, min_b);
        const s_i = if (max_ab < 1e-12) 0.0 else (min_b - a_i) / max_ab;
        total += s_i;
        count += 1;
    }
    if (count == 0) return 0.0;
    return total / @as(f64, @floatFromInt(count));
}

// ============================================================================
// PCA (Principal Component Analysis) via power iteration
// ============================================================================

pub const PCA = struct {
    components: []f64,  // n_components x n_features (row-major)
    mean: []f64,        // n_features
    n_components: usize,
    n_features: usize,
    allocator: Allocator,

    pub fn fit(allocator: Allocator, X: []const f64, n_samples: usize, n_features: usize, n_components: usize, seed: u64) !PCA {
        var rng = SimpleRng.init(seed);
        const mean = try allocator.alloc(f64, n_features);
        const centered = try allocator.alloc(f64, n_samples * n_features);
        defer allocator.free(centered);

        // Compute mean
        for (0..n_features) |j| {
            var sum: f64 = 0.0;
            for (0..n_samples) |i| sum += X[i * n_features + j];
            mean[j] = sum / @as(f64, @floatFromInt(n_samples));
        }

        // Center data
        for (0..n_samples) |i| {
            for (0..n_features) |j| {
                centered[i * n_features + j] = X[i * n_features + j] - mean[j];
            }
        }

        const components = try allocator.alloc(f64, n_components * n_features);
        const temp = try allocator.alloc(f64, n_features);
        defer allocator.free(temp);
        const proj = try allocator.alloc(f64, n_samples);
        defer allocator.free(proj);

        // Power iteration for each component
        for (0..n_components) |comp| {
            // Random init
            for (0..n_features) |j| components[comp * n_features + j] = rng.float64() - 0.5;

            // Power iteration (100 iters)
            for (0..100) |_| {
                // Compute X^T * X * v
                // First: proj = X * v
                for (0..n_samples) |i| {
                    var dot: f64 = 0.0;
                    for (0..n_features) |j| dot += centered[i * n_features + j] * components[comp * n_features + j];
                    proj[i] = dot;
                }
                // Then: new_v = X^T * proj
                for (0..n_features) |j| {
                    var sum: f64 = 0.0;
                    for (0..n_samples) |i| sum += centered[i * n_features + j] * proj[i];
                    temp[j] = sum;
                }

                // Subtract projections onto previous components (deflation)
                for (0..comp) |prev| {
                    var dot: f64 = 0.0;
                    for (0..n_features) |j| dot += temp[j] * components[prev * n_features + j];
                    for (0..n_features) |j| temp[j] -= dot * components[prev * n_features + j];
                }

                // Normalize
                var norm: f64 = 0.0;
                for (0..n_features) |j| norm += temp[j] * temp[j];
                norm = @sqrt(norm);
                if (norm < 1e-12) break;
                for (0..n_features) |j| components[comp * n_features + j] = temp[j] / norm;
            }
        }

        return PCA{
            .components = components,
            .mean = mean,
            .n_components = n_components,
            .n_features = n_features,
            .allocator = allocator,
        };
    }

    pub fn transform(self: *const PCA, X: []const f64, n_samples: usize, out: []f64) void {
        for (0..n_samples) |i| {
            for (0..self.n_components) |comp| {
                var dot: f64 = 0.0;
                for (0..self.n_features) |j| {
                    dot += (X[i * self.n_features + j] - self.mean[j]) * self.components[comp * self.n_features + j];
                }
                out[i * self.n_components + comp] = dot;
            }
        }
    }

    pub fn deinit(self: *PCA) void {
        self.allocator.free(self.components);
        self.allocator.free(self.mean);
    }
};

// ============================================================================
// Tests
// ============================================================================

test "SimpleRng produces values" {
    var rng = SimpleRng.init(42);
    const v1 = rng.next();
    const v2 = rng.next();
    try std.testing.expect(v1 != v2);
    const f = rng.float64();
    try std.testing.expect(f >= 0.0 and f < 1.0);
}

test "euclideanDist" {
    const a_vec = [_]f64{ 0.0, 0.0 };
    const b_vec = [_]f64{ 3.0, 4.0 };
    const d = euclideanDist(&a_vec, &b_vec, 2);
    try std.testing.expectApproxEqAbs(d, 5.0, 1e-10);
}

test "standardize" {
    const X = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0, 6.0 };
    var out: [6]f64 = undefined;
    var means: [2]f64 = undefined;
    var stds: [2]f64 = undefined;
    standardize(&X, 3, 2, &out, &means, &stds);
    try std.testing.expectApproxEqAbs(means[0], 3.0, 1e-10);
    try std.testing.expectApproxEqAbs(means[1], 4.0, 1e-10);
}

test "accuracy" {
    const y_true = [_]f64{ 0.0, 1.0, 1.0, 0.0 };
    const y_pred = [_]f64{ 0.0, 1.0, 0.0, 0.0 };
    const acc = accuracy(&y_true, &y_pred, 4);
    try std.testing.expectApproxEqAbs(acc, 0.75, 1e-10);
}

test "mse" {
    const y_true = [_]f64{ 1.0, 2.0, 3.0 };
    const y_pred = [_]f64{ 1.0, 2.0, 3.0 };
    const m = meanSquaredError(&y_true, &y_pred, 3);
    try std.testing.expectApproxEqAbs(m, 0.0, 1e-10);
}

test "LinearRegression simple" {
    const allocator = std.testing.allocator;
    // y = 2*x + 1
    const X = [_]f64{ 1.0, 2.0, 3.0, 4.0 };
    const y = [_]f64{ 3.0, 5.0, 7.0, 9.0 };
    var model = try LinearRegression.fit(allocator, &X, &y, 4, 1);
    defer model.deinit();
    var pred: [4]f64 = undefined;
    model.predict(&X, 4, &pred);
    for (0..4) |i| {
        try std.testing.expectApproxEqAbs(pred[i], y[i], 1e-6);
    }
}

test "KMeans basic" {
    const allocator = std.testing.allocator;
    // Two clear clusters
    const X = [_]f64{ 0.0, 0.0, 0.1, 0.1, 10.0, 10.0, 10.1, 10.1 };
    var model = try KMeans.fit(allocator, &X, 4, 2, 2, 100, 42);
    defer model.deinit();
    var labels: [4]f64 = undefined;
    try model.predict(allocator, &X, 4, &labels);
    // Points 0,1 should be same cluster; points 2,3 should be same cluster
    try std.testing.expectApproxEqAbs(labels[0], labels[1], 0.0);
    try std.testing.expectApproxEqAbs(labels[2], labels[3], 0.0);
    try std.testing.expect(labels[0] != labels[2]);
}

test "GaussianNB basic" {
    const allocator = std.testing.allocator;
    const X = [_]f64{ 1.0, 2.0, 1.5, 2.5, 5.0, 6.0, 5.5, 6.5 };
    const y = [_]f64{ 0.0, 0.0, 1.0, 1.0 };
    var model = try GaussianNB.fit(allocator, &X, &y, 4, 2);
    defer model.deinit();
    var pred: [4]f64 = undefined;
    model.predict(&X, 4, &pred);
    try std.testing.expectApproxEqAbs(pred[0], 0.0, 0.0);
    try std.testing.expectApproxEqAbs(pred[1], 0.0, 0.0);
    try std.testing.expectApproxEqAbs(pred[2], 1.0, 0.0);
    try std.testing.expectApproxEqAbs(pred[3], 1.0, 0.0);
}
