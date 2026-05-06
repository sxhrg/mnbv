const std = @import("std");
const Allocator = std.mem.Allocator;
const math = std.math;

// ============================================================================
// CSR (Compressed Sparse Row) Format
// ============================================================================

pub const CsrMatrix = struct {
    values: []f64,
    col_indices: []u32,
    row_ptr: []u32,
    nrows: u32,
    ncols: u32,
    nnz: u32,
    allocator: Allocator,

    pub fn init(allocator: Allocator, nrows: u32, ncols: u32, nnz: u32) !CsrMatrix {
        const values = try allocator.alloc(f64, nnz);
        const col_indices = try allocator.alloc(u32, nnz);
        const row_ptr = try allocator.alloc(u32, @as(usize, nrows) + 1);
        @memset(values, 0.0);
        @memset(col_indices, 0);
        @memset(row_ptr, 0);
        return CsrMatrix{
            .values = values,
            .col_indices = col_indices,
            .row_ptr = row_ptr,
            .nrows = nrows,
            .ncols = ncols,
            .nnz = nnz,
            .allocator = allocator,
        };
    }

    pub fn deinit(self: *CsrMatrix) void {
        self.allocator.free(self.values);
        self.allocator.free(self.col_indices);
        self.allocator.free(self.row_ptr);
        self.* = undefined;
    }

    pub fn fromTriplets(
        allocator: Allocator,
        rows: []const u32,
        cols: []const u32,
        vals: []const f64,
        nrows: u32,
        ncols: u32,
    ) !CsrMatrix {
        const nnz: u32 = @intCast(vals.len);
        var mat = try CsrMatrix.init(allocator, nrows, ncols, nnz);

        // Count entries per row
        for (rows) |r| {
            mat.row_ptr[@as(usize, r) + 1] += 1;
        }
        // Cumulative sum to get row_ptr
        for (1..@as(usize, nrows) + 1) |i| {
            mat.row_ptr[i] += mat.row_ptr[i - 1];
        }
        // Fill values and col_indices using a workspace copy of row_ptr
        const work = try allocator.alloc(u32, @as(usize, nrows));
        defer allocator.free(work);
        @memcpy(work, mat.row_ptr[0..nrows]);

        for (0..nnz) |k| {
            const r = rows[k];
            const dest = work[r];
            mat.values[dest] = vals[k];
            mat.col_indices[dest] = cols[k];
            work[r] += 1;
        }
        return mat;
    }

    pub fn get(self: *const CsrMatrix, row: u32, col: u32) f64 {
        const start = self.row_ptr[row];
        const end = self.row_ptr[@as(usize, row) + 1];
        for (start..end) |idx| {
            if (self.col_indices[idx] == col) {
                return self.values[idx];
            }
        }
        return 0.0;
    }

    pub fn toDense(self: *const CsrMatrix, allocator: Allocator) ![]f64 {
        const size = @as(usize, self.nrows) * @as(usize, self.ncols);
        const dense = try allocator.alloc(f64, size);
        @memset(dense, 0.0);
        for (0..self.nrows) |i| {
            const start = self.row_ptr[i];
            const end = self.row_ptr[i + 1];
            for (start..end) |idx| {
                const j = self.col_indices[idx];
                dense[i * @as(usize, self.ncols) + j] = self.values[idx];
            }
        }
        return dense;
    }
};

// ============================================================================
// COO (Coordinate) Format
// ============================================================================

pub const CooMatrix = struct {
    rows: []u32,
    cols: []u32,
    values: []f64,
    nrows: u32,
    ncols: u32,
    nnz: u32,
    allocator: Allocator,

    pub fn init(allocator: Allocator, nrows: u32, ncols: u32, nnz: u32) !CooMatrix {
        const r = try allocator.alloc(u32, nnz);
        const c = try allocator.alloc(u32, nnz);
        const v = try allocator.alloc(f64, nnz);
        @memset(r, 0);
        @memset(c, 0);
        @memset(v, 0.0);
        return CooMatrix{
            .rows = r,
            .cols = c,
            .values = v,
            .nrows = nrows,
            .ncols = ncols,
            .nnz = nnz,
            .allocator = allocator,
        };
    }

    pub fn deinit(self: *CooMatrix) void {
        self.allocator.free(self.rows);
        self.allocator.free(self.cols);
        self.allocator.free(self.values);
        self.* = undefined;
    }

    pub fn toCsr(self: *const CooMatrix, allocator: Allocator) !CsrMatrix {
        return CsrMatrix.fromTriplets(allocator, self.rows, self.cols, self.values, self.nrows, self.ncols);
    }
};


// ============================================================================
// Sparse Matrix Operations
// ============================================================================

/// Sparse matrix-vector multiply: y = A * x
pub fn csrMatVec(A: *const CsrMatrix, x: []const f64, y: []f64) void {
    for (0..A.nrows) |i| {
        var sum: f64 = 0.0;
        const start = A.row_ptr[i];
        const end = A.row_ptr[i + 1];
        for (start..end) |idx| {
            sum += A.values[idx] * x[A.col_indices[idx]];
        }
        y[i] = sum;
    }
}

/// Sparse matrix-matrix multiply: C = A * B (both CSR)
pub fn csrMatMat(A: *const CsrMatrix, B: *const CsrMatrix, allocator: Allocator) !CsrMatrix {
    // First pass: count nnz per row of C
    const c_row_ptr = try allocator.alloc(u32, @as(usize, A.nrows) + 1);
    defer allocator.free(c_row_ptr);
    @memset(c_row_ptr, 0);

    // Marker array to track columns seen in current row
    const marker = try allocator.alloc(i64, B.ncols);
    defer allocator.free(marker);
    @memset(marker, -1);

    for (0..A.nrows) |i| {
        var row_nnz: u32 = 0;
        const a_start = A.row_ptr[i];
        const a_end = A.row_ptr[i + 1];
        for (a_start..a_end) |ja_idx| {
            const ka = A.col_indices[ja_idx];
            const b_start = B.row_ptr[ka];
            const b_end = B.row_ptr[@as(usize, ka) + 1];
            for (b_start..b_end) |jb_idx| {
                const col = B.col_indices[jb_idx];
                if (marker[col] != @as(i64, @intCast(i))) {
                    marker[col] = @intCast(i);
                    row_nnz += 1;
                }
            }
        }
        c_row_ptr[i + 1] = row_nnz;
    }

    // Prefix sum
    for (1..@as(usize, A.nrows) + 1) |i| {
        c_row_ptr[i] += c_row_ptr[i - 1];
    }
    const c_nnz = c_row_ptr[A.nrows];

    // Second pass: fill values
    var C = try CsrMatrix.init(allocator, A.nrows, B.ncols, c_nnz);
    @memcpy(C.row_ptr, c_row_ptr);

    const temp_vals = try allocator.alloc(f64, B.ncols);
    defer allocator.free(temp_vals);
    @memset(marker, -1);

    for (0..A.nrows) |i| {
        var pos = C.row_ptr[i];
        @memset(temp_vals, 0.0);
        const a_start = A.row_ptr[i];
        const a_end = A.row_ptr[i + 1];
        for (a_start..a_end) |ja_idx| {
            const a_val = A.values[ja_idx];
            const ka = A.col_indices[ja_idx];
            const b_start = B.row_ptr[ka];
            const b_end = B.row_ptr[@as(usize, ka) + 1];
            for (b_start..b_end) |jb_idx| {
                const col = B.col_indices[jb_idx];
                if (marker[col] != @as(i64, @intCast(i))) {
                    marker[col] = @intCast(i);
                    C.col_indices[pos] = col;
                    temp_vals[col] = a_val * B.values[jb_idx];
                    pos += 1;
                } else {
                    temp_vals[col] += a_val * B.values[jb_idx];
                }
            }
        }
        // Write accumulated values
        const c_start = C.row_ptr[i];
        const c_end = C.row_ptr[i + 1];
        for (c_start..c_end) |idx| {
            C.values[idx] = temp_vals[C.col_indices[idx]];
        }
    }
    return C;
}

/// Sparse matrix addition: C = A + B
pub fn csrAdd(A: *const CsrMatrix, B: *const CsrMatrix, allocator: Allocator) !CsrMatrix {
    // Collect triplets for the sum
    const max_nnz = @as(usize, A.nnz) + @as(usize, B.nnz);
    var t_rows = try allocator.alloc(u32, max_nnz);
    defer allocator.free(t_rows);
    var t_cols = try allocator.alloc(u32, max_nnz);
    defer allocator.free(t_cols);
    var t_vals = try allocator.alloc(f64, max_nnz);
    defer allocator.free(t_vals);

    var count: usize = 0;
    for (0..A.nrows) |i| {
        // Merge row i from A and B
        var ja = A.row_ptr[i];
        var jb = B.row_ptr[i];
        const ja_end = A.row_ptr[i + 1];
        const jb_end = B.row_ptr[i + 1];

        while (ja < ja_end and jb < jb_end) {
            const ca = A.col_indices[ja];
            const cb = B.col_indices[jb];
            if (ca < cb) {
                t_rows[count] = @intCast(i);
                t_cols[count] = ca;
                t_vals[count] = A.values[ja];
                count += 1;
                ja += 1;
            } else if (ca > cb) {
                t_rows[count] = @intCast(i);
                t_cols[count] = cb;
                t_vals[count] = B.values[jb];
                count += 1;
                jb += 1;
            } else {
                const s = A.values[ja] + B.values[jb];
                if (s != 0.0) {
                    t_rows[count] = @intCast(i);
                    t_cols[count] = ca;
                    t_vals[count] = s;
                    count += 1;
                }
                ja += 1;
                jb += 1;
            }
        }
        while (ja < ja_end) {
            t_rows[count] = @intCast(i);
            t_cols[count] = A.col_indices[ja];
            t_vals[count] = A.values[ja];
            count += 1;
            ja += 1;
        }
        while (jb < jb_end) {
            t_rows[count] = @intCast(i);
            t_cols[count] = B.col_indices[jb];
            t_vals[count] = B.values[jb];
            count += 1;
            jb += 1;
        }
    }

    return CsrMatrix.fromTriplets(allocator, t_rows[0..count], t_cols[0..count], t_vals[0..count], A.nrows, A.ncols);
}

/// In-place scale: A = scalar * A
pub fn csrScale(A: *CsrMatrix, scalar: f64) void {
    for (A.values) |*v| {
        v.* *= scalar;
    }
}

/// Transpose: B = A^T
pub fn csrTranspose(A: *const CsrMatrix, allocator: Allocator) !CsrMatrix {
    var B = try CsrMatrix.init(allocator, A.ncols, A.nrows, A.nnz);

    // Count entries per column of A (= per row of B)
    for (0..A.nnz) |idx| {
        B.row_ptr[@as(usize, A.col_indices[idx]) + 1] += 1;
    }
    for (1..@as(usize, A.ncols) + 1) |i| {
        B.row_ptr[i] += B.row_ptr[i - 1];
    }

    const work = try allocator.alloc(u32, A.ncols);
    defer allocator.free(work);
    @memcpy(work, B.row_ptr[0..A.ncols]);

    for (0..A.nrows) |i| {
        const start = A.row_ptr[i];
        const end = A.row_ptr[i + 1];
        for (start..end) |idx| {
            const col = A.col_indices[idx];
            const dest = work[col];
            B.col_indices[dest] = @intCast(i);
            B.values[dest] = A.values[idx];
            work[col] += 1;
        }
    }
    return B;
}

/// Frobenius norm: sqrt(sum of squares of all values)
pub fn csrNorm(A: *const CsrMatrix) f64 {
    var sum: f64 = 0.0;
    for (A.values) |v| {
        sum += v * v;
    }
    return @sqrt(sum);
}


// ============================================================================
// Sparse Solvers
// ============================================================================

/// Conjugate Gradient solver for symmetric positive-definite systems.
/// Solves A*x = b. x0 is the initial guess; result is written into returned slice.
pub fn conjugateGradient(
    A: *const CsrMatrix,
    b: []const f64,
    x0: []const f64,
    tol: f64,
    max_iter: u32,
    allocator: Allocator,
) ![]f64 {
    const n = A.nrows;
    const x = try allocator.alloc(f64, n);
    @memcpy(x, x0);

    const r = try allocator.alloc(f64, n);
    defer allocator.free(r);
    const p = try allocator.alloc(f64, n);
    defer allocator.free(p);
    const ap = try allocator.alloc(f64, n);
    defer allocator.free(ap);

    // r = b - A*x0
    csrMatVec(A, x, r);
    for (0..n) |i| {
        r[i] = b[i] - r[i];
    }
    @memcpy(p, r);

    var rs_old = dot(r, r);

    for (0..max_iter) |_| {
        csrMatVec(A, p, ap);
        const p_ap = dot(p, ap);
        if (p_ap == 0.0) break;
        const alpha = rs_old / p_ap;

        for (0..n) |i| {
            x[i] += alpha * p[i];
            r[i] -= alpha * ap[i];
        }

        const rs_new = dot(r, r);
        if (@sqrt(rs_new) < tol) break;

        const beta = rs_new / rs_old;
        for (0..n) |i| {
            p[i] = r[i] + beta * p[i];
        }
        rs_old = rs_new;
    }
    return x;
}

/// GMRES solver for general (non-symmetric) systems.
/// Solves A*x = b with restarted GMRES(restart).
pub fn gmres(
    A: *const CsrMatrix,
    b: []const f64,
    x0: []const f64,
    restart: u32,
    tol: f64,
    max_iter: u32,
    allocator: Allocator,
) ![]f64 {
    const n: usize = A.nrows;
    const m: usize = restart;
    const x = try allocator.alloc(f64, n);
    @memcpy(x, x0);

    const w = try allocator.alloc(f64, n);
    defer allocator.free(w);
    const r = try allocator.alloc(f64, n);
    defer allocator.free(r);

    // Hessenberg matrix H (m+1 x m), stored column-major
    const H = try allocator.alloc(f64, (m + 1) * m);
    defer allocator.free(H);

    // Basis vectors V: (m+1) vectors of length n
    const V = try allocator.alloc(f64, (m + 1) * n);
    defer allocator.free(V);

    const cs = try allocator.alloc(f64, m);
    defer allocator.free(cs);
    const sn = try allocator.alloc(f64, m);
    defer allocator.free(sn);
    const g = try allocator.alloc(f64, m + 1);
    defer allocator.free(g);
    const y_buf = try allocator.alloc(f64, m);
    defer allocator.free(y_buf);

    for (0..max_iter) |_| {
        // r = b - A*x
        csrMatVec(A, x, r);
        for (0..n) |i| r[i] = b[i] - r[i];

        const beta = vecNorm(r);
        if (beta < tol) break;

        // V[0] = r / beta
        for (0..n) |i| V[i] = r[i] / beta;

        @memset(H, 0.0);
        @memset(g, 0.0);
        g[0] = beta;

        var j: usize = 0;
        while (j < m) : (j += 1) {
            // w = A * V[j]
            csrMatVec(A, V[j * n .. (j + 1) * n], w);

            // Arnoldi: orthogonalize against V[0..j+1]
            for (0..j + 1) |i_k| {
                const h_val = dot(w, V[i_k * n .. (i_k + 1) * n]);
                H[i_k + j * (m + 1)] = h_val;
                for (0..n) |i| w[i] -= h_val * V[i_k * n + i];
            }
            const h_next = vecNorm(w);
            H[j + 1 + j * (m + 1)] = h_next;

            if (h_next < 1e-14) {
                j += 1;
                break;
            }
            // V[j+1] = w / h_next
            for (0..n) |i| V[(j + 1) * n + i] = w[i] / h_next;

            // Apply previous Givens rotations to column j of H
            for (0..j) |i_k| {
                const tmp = cs[i_k] * H[i_k + j * (m + 1)] + sn[i_k] * H[i_k + 1 + j * (m + 1)];
                H[i_k + 1 + j * (m + 1)] = -sn[i_k] * H[i_k + j * (m + 1)] + cs[i_k] * H[i_k + 1 + j * (m + 1)];
                H[i_k + j * (m + 1)] = tmp;
            }

            // Compute new Givens rotation
            const a_val = H[j + j * (m + 1)];
            const b_val = H[j + 1 + j * (m + 1)];
            const rr = @sqrt(a_val * a_val + b_val * b_val);
            if (rr > 0) {
                cs[j] = a_val / rr;
                sn[j] = b_val / rr;
            } else {
                cs[j] = 1.0;
                sn[j] = 0.0;
            }
            H[j + j * (m + 1)] = rr;
            H[j + 1 + j * (m + 1)] = 0.0;

            // Apply to g
            const tmp_g = cs[j] * g[j] + sn[j] * g[j + 1];
            g[j + 1] = -sn[j] * g[j] + cs[j] * g[j + 1];
            g[j] = tmp_g;

            if (@abs(g[j + 1]) < tol) {
                j += 1;
                break;
            }
        }

        // Back-substitution: solve H[0..j, 0..j] * y = g[0..j]
        const k = j;
        for (0..k) |i| y_buf[i] = g[i];
        var ii: usize = k;
        while (ii > 0) {
            ii -= 1;
            var s: f64 = y_buf[ii];
            for (ii + 1..k) |jj| {
                s -= H[ii + jj * (m + 1)] * y_buf[jj];
            }
            y_buf[ii] = s / H[ii + ii * (m + 1)];
        }

        // x = x + V * y
        for (0..n) |i| {
            var s: f64 = 0.0;
            for (0..k) |jj| {
                s += V[jj * n + i] * y_buf[jj];
            }
            x[i] += s;
        }

        if (@abs(g[k]) < tol) break;
    }
    return x;
}

/// Jacobi iterative solver: solves A*x = b.
/// Requires A to have non-zero diagonal entries.
pub fn jacobi(
    A: *const CsrMatrix,
    b: []const f64,
    x0: []const f64,
    tol: f64,
    max_iter: u32,
    allocator: Allocator,
) ![]f64 {
    const n = A.nrows;
    const x = try allocator.alloc(f64, n);
    @memcpy(x, x0);
    const x_new = try allocator.alloc(f64, n);
    defer allocator.free(x_new);

    for (0..max_iter) |_| {
        for (0..n) |i| {
            var sigma: f64 = 0.0;
            var diag: f64 = 1.0;
            const start = A.row_ptr[i];
            const end = A.row_ptr[i + 1];
            for (start..end) |idx| {
                const j = A.col_indices[idx];
                if (j == @as(u32, @intCast(i))) {
                    diag = A.values[idx];
                } else {
                    sigma += A.values[idx] * x[j];
                }
            }
            x_new[i] = (b[i] - sigma) / diag;
        }

        // Check convergence: ||x_new - x||
        var diff: f64 = 0.0;
        for (0..n) |i| {
            const d = x_new[i] - x[i];
            diff += d * d;
        }
        @memcpy(x, x_new);
        if (@sqrt(diff) < tol) break;
    }
    return x;
}

// Helper: dot product
fn dot(a: []const f64, b: []const f64) f64 {
    var s: f64 = 0.0;
    const len = @min(a.len, b.len);
    for (0..len) |i| {
        s += a[i] * b[i];
    }
    return s;
}

// Helper: vector 2-norm
fn vecNorm(v: []const f64) f64 {
    return @sqrt(dot(v, v));
}


// ============================================================================
// Sparse Utilities
// ============================================================================

/// Sparse identity matrix of size n x n.
pub fn speye(n: u32, allocator: Allocator) !CsrMatrix {
    var mat = try CsrMatrix.init(allocator, n, n, n);
    for (0..n) |i| {
        mat.row_ptr[i] = @intCast(i);
        mat.col_indices[i] = @intCast(i);
        mat.values[i] = 1.0;
    }
    mat.row_ptr[n] = n;
    return mat;
}

/// Sparse diagonal matrix from a dense diagonal vector.
pub fn spdiag(diag: []const f64, allocator: Allocator) !CsrMatrix {
    const n: u32 = @intCast(diag.len);
    var mat = try CsrMatrix.init(allocator, n, n, n);
    for (0..n) |i| {
        mat.row_ptr[i] = @intCast(i);
        mat.col_indices[i] = @intCast(i);
        mat.values[i] = diag[i];
    }
    mat.row_ptr[n] = n;
    return mat;
}

/// Random sparse matrix with given density (0..1).
pub fn sprand(nrows: u32, ncols: u32, density: f64, rng: std.Random, allocator: Allocator) !CsrMatrix {
    const total = @as(usize, nrows) * @as(usize, ncols);
    const expected_nnz = @as(usize, @intFromFloat(@as(f64, @floatFromInt(total)) * density));
    const cap = if (expected_nnz > 0) expected_nnz else 1;

    var rows_list = std.ArrayList(u32).init(allocator);
    defer rows_list.deinit();
    var cols_list = std.ArrayList(u32).init(allocator);
    defer cols_list.deinit();
    var vals_list = std.ArrayList(f64).init(allocator);
    defer vals_list.deinit();

    try rows_list.ensureTotalCapacity(cap);
    try cols_list.ensureTotalCapacity(cap);
    try vals_list.ensureTotalCapacity(cap);

    for (0..nrows) |i| {
        for (0..ncols) |j| {
            const sample = rng.float(f64);
            if (sample < density) {
                try rows_list.append(@intCast(i));
                try cols_list.append(@intCast(j));
                try vals_list.append(rng.float(f64));
            }
        }
    }

    if (rows_list.items.len == 0) {
        // Return empty matrix
        return CsrMatrix.init(allocator, nrows, ncols, 0);
    }

    return CsrMatrix.fromTriplets(
        allocator,
        rows_list.items,
        cols_list.items,
        vals_list.items,
        nrows,
        ncols,
    );
}

// ============================================================================
// Tests
// ============================================================================

test "fromTriplets and get" {
    const allocator = std.testing.allocator;
    // Build a 3x3 matrix:
    // [1 0 2]
    // [0 3 0]
    // [4 0 5]
    const rows = [_]u32{ 0, 0, 1, 2, 2 };
    const cols = [_]u32{ 0, 2, 1, 0, 2 };
    const vals = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0 };

    var mat = try CsrMatrix.fromTriplets(allocator, &rows, &cols, &vals, 3, 3);
    defer mat.deinit();

    try std.testing.expectApproxEqAbs(@as(f64, 1.0), mat.get(0, 0), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 2.0), mat.get(0, 2), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 3.0), mat.get(1, 1), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 4.0), mat.get(2, 0), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 5.0), mat.get(2, 2), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), mat.get(0, 1), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), mat.get(1, 0), 1e-12);
}

test "csrMatVec" {
    const allocator = std.testing.allocator;
    // A = [[1, 0, 2], [0, 3, 0], [4, 0, 5]]
    const rows = [_]u32{ 0, 0, 1, 2, 2 };
    const cols = [_]u32{ 0, 2, 1, 0, 2 };
    const vals = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0 };

    var A = try CsrMatrix.fromTriplets(allocator, &rows, &cols, &vals, 3, 3);
    defer A.deinit();

    const x = [_]f64{ 1.0, 2.0, 3.0 };
    var y: [3]f64 = undefined;
    csrMatVec(&A, &x, &y);

    // y = [1*1+2*3, 3*2, 4*1+5*3] = [7, 6, 19]
    try std.testing.expectApproxEqAbs(@as(f64, 7.0), y[0], 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 6.0), y[1], 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 19.0), y[2], 1e-12);
}

test "conjugateGradient" {
    const allocator = std.testing.allocator;
    // SPD matrix: A = [[4, 1], [1, 3]]
    const rows = [_]u32{ 0, 0, 1, 1 };
    const cols = [_]u32{ 0, 1, 0, 1 };
    const vals = [_]f64{ 4.0, 1.0, 1.0, 3.0 };

    var A = try CsrMatrix.fromTriplets(allocator, &rows, &cols, &vals, 2, 2);
    defer A.deinit();

    const b = [_]f64{ 1.0, 2.0 };
    const x0 = [_]f64{ 0.0, 0.0 };

    const x = try conjugateGradient(&A, &b, &x0, 1e-10, 100, allocator);
    defer allocator.free(x);

    // Exact solution: x = [1/11, 7/11] ~ [0.0909, 0.6364]
    try std.testing.expectApproxEqAbs(@as(f64, 1.0 / 11.0), x[0], 1e-8);
    try std.testing.expectApproxEqAbs(@as(f64, 7.0 / 11.0), x[1], 1e-8);
}

test "csrTranspose" {
    const allocator = std.testing.allocator;
    // A = [[1, 2], [0, 3], [4, 0]]  (3x2)
    const rows = [_]u32{ 0, 0, 1, 2 };
    const cols = [_]u32{ 0, 1, 1, 0 };
    const vals = [_]f64{ 1.0, 2.0, 3.0, 4.0 };

    var A = try CsrMatrix.fromTriplets(allocator, &rows, &cols, &vals, 3, 2);
    defer A.deinit();

    var At = try csrTranspose(&A, allocator);
    defer At.deinit();

    try std.testing.expectEqual(@as(u32, 2), At.nrows);
    try std.testing.expectEqual(@as(u32, 3), At.ncols);
    // A^T = [[1, 0, 4], [2, 3, 0]]
    try std.testing.expectApproxEqAbs(@as(f64, 1.0), At.get(0, 0), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), At.get(0, 1), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 4.0), At.get(0, 2), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 2.0), At.get(1, 0), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 3.0), At.get(1, 1), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), At.get(1, 2), 1e-12);
}

test "csrAdd" {
    const allocator = std.testing.allocator;
    // A = [[1, 0], [0, 2]]
    const a_rows = [_]u32{ 0, 1 };
    const a_cols = [_]u32{ 0, 1 };
    const a_vals = [_]f64{ 1.0, 2.0 };
    var A = try CsrMatrix.fromTriplets(allocator, &a_rows, &a_cols, &a_vals, 2, 2);
    defer A.deinit();

    // B = [[3, 1], [0, 4]]
    const b_rows = [_]u32{ 0, 0, 1 };
    const b_cols = [_]u32{ 0, 1, 1 };
    const b_vals = [_]f64{ 3.0, 1.0, 4.0 };
    var B = try CsrMatrix.fromTriplets(allocator, &b_rows, &b_cols, &b_vals, 2, 2);
    defer B.deinit();

    var C = try csrAdd(&A, &B, allocator);
    defer C.deinit();

    // C = [[4, 1], [0, 6]]
    try std.testing.expectApproxEqAbs(@as(f64, 4.0), C.get(0, 0), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 1.0), C.get(0, 1), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), C.get(1, 0), 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 6.0), C.get(1, 1), 1e-12);
}
