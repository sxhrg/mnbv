# Algorithm Optimization Guide | 算法优化指南

## Table of Contents | 目录

1. [Numerical Stability](#numerical-stability) | 数值稳定性
2. [Complexity Analysis](#complexity-analysis) | 复杂度分析
3. [Data Structure Selection](#data-structure-selection) | 数据结构选择
4. [Sparse Matrix Optimization](#sparse-matrix-optimization) | 稀疏矩阵优化
5. [Iterative Algorithm Acceleration](#iterative-algorithm-acceleration) | 迭代算法加速

---

## Numerical Stability | 数值稳定性

### Avoiding Catastrophic Cancellation | 避免灾难性抵消

```cpp
// Bad: Catastrophic cancellation | 差: 灾难性抵消
double bad_quadratic(double a, double b, double c) {
    double discriminant = b*b - 4*a*c;
    double x1 = (-b + sqrt(discriminant)) / (2*a);
    double x2 = (-b - sqrt(discriminant)) / (2*a);
    return x1;  // Loss of precision when b^2 >> 4ac
}

// Good: Numerically stable version | 好: 数值稳定版本
double stable_quadratic(double a, double b, double c) {
    double discriminant = b*b - 4*a*c;
    double q = -0.5 * (b + copysign(sqrt(discriminant), b));
    double x1 = q / a;
    double x2 = c / q;
    return x1;
}
```

### Kahan Summation | Kahan求和

```cpp
// Bad: Naive summation loses precision | 差: 朴素求和损失精度
float naive_sum(const float* data, size_t n) {
    float sum = 0.0f;
    for (size_t i = 0; i < n; i++) {
        sum += data[i];
    }
    return sum;
}

// Good: Kahan compensated summation | 好: Kahan补偿求和
float kahan_sum(const float* data, size_t n) {
    float sum = 0.0f;
    float c = 0.0f;  // Compensation for lost low-order bits
    
    for (size_t i = 0; i < n; i++) {
        float y = data[i] - c;
        float t = sum + y;
        c = (t - sum) - y;
        sum = t;
    }
    
    return sum;
}

// Example: Sum 1e8 + 1e-8 repeated 1e8 times
// Naive: 1.0e8 (wrong!)
// Kahan: 1.0e8 + 1.0 (correct!)
```

**Accuracy**: 10-100x better precision for large sums  
**精度**: 大型求和精度提高10-100倍

### Stable Matrix Operations | 稳定的矩阵运算

```cpp
// Use QR decomposition instead of normal equations
// 使用QR分解而非正规方程

// Bad: Normal equations (numerically unstable)
// 差: 正规方程（数值不稳定）
// A^T A x = A^T b
// Condition number squared!

// Good: QR decomposition (stable)
// 好: QR分解（稳定）
void solve_least_squares_qr(const Matrix& A, const Vector& b, Vector& x) {
    // A = QR
    Matrix Q, R;
    qr_decomposition(A, Q, R);
    
    // Solve R x = Q^T b
    Vector Qtb = Q.transpose() * b;
    back_substitution(R, Qtb, x);
}
```

---

## Complexity Analysis | 复杂度分析

### Time Complexity Examples | 时间复杂度示例

```cpp
// O(n^3) - Naive matrix multiplication | O(n^3) - 朴素矩阵乘法
void matmul_naive(float* A, float* B, float* C, int n) {
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            float sum = 0.0f;
            for (int k = 0; k < n; k++) {
                sum += A[i*n + k] * B[k*n + j];
            }
            C[i*n + j] = sum;
        }
    }
}

// O(n^2.807) - Strassen's algorithm | O(n^2.807) - Strassen算法
// Faster for large matrices (n > 1000)
// 对大矩阵更快（n > 1000）

// O(n log n) - FFT convolution | O(n log n) - FFT卷积
void convolve_fft(const float* a, const float* b, float* c, int n) {
    // Instead of O(n^2) direct convolution
    // 而非O(n^2)的直接卷积
    fft(a, n);
    fft(b, n);
    multiply_pointwise(a, b, c, n);
    ifft(c, n);
}
```

### Space-Time Tradeoffs | 时空权衡

```cpp
// Memoization: Trade space for time | 记忆化: 用空间换时间

// Bad: O(2^n) time, O(n) space | 差: O(2^n)时间，O(n)空间
int fibonacci_recursive(int n) {
    if (n <= 1) return n;
    return fibonacci_recursive(n-1) + fibonacci_recursive(n-2);
}

// Good: O(n) time, O(n) space | 好: O(n)时间，O(n)空间
int fibonacci_memoized(int n, std::unordered_map<int, int>& memo) {
    if (n <= 1) return n;
    if (memo.count(n)) return memo[n];
    memo[n] = fibonacci_memoized(n-1, memo) + fibonacci_memoized(n-2, memo);
    return memo[n];
}

// Best: O(n) time, O(1) space | 最好: O(n)时间，O(1)空间
int fibonacci_iterative(int n) {
    if (n <= 1) return n;
    int a = 0, b = 1;
    for (int i = 2; i <= n; i++) {
        int c = a + b;
        a = b;
        b = c;
    }
    return b;
}
```

---

## Data Structure Selection | 数据结构选择

### Performance Characteristics | 性能特征

```
Operation          | Array | Linked List | Hash Table | Binary Tree
-------------------|-------|-------------|------------|------------
Access by index    | O(1)  | O(n)        | -          | -
Search             | O(n)  | O(n)        | O(1) avg   | O(log n)
Insert at end      | O(1)* | O(1)        | O(1) avg   | O(log n)
Insert at start    | O(n)  | O(1)        | O(1) avg   | O(log n)
Delete             | O(n)  | O(1)**      | O(1) avg   | O(log n)
Memory overhead    | Low   | High        | Medium     | Medium

* Amortized | 摊销
** If position known | 如果位置已知
```

### Choosing the Right Structure | 选择正确的结构

```cpp
// Frequent random access → std::vector | 频繁随机访问 → std::vector
std::vector<float> data;
float value = data[1000];  // O(1)

// Frequent insertion/deletion at ends → std::deque | 频繁在两端插入/删除 → std::deque
std::deque<Task> queue;
queue.push_back(task);   // O(1)
queue.pop_front();       // O(1)

// Frequent lookup by key → std::unordered_map | 频繁按键查找 → std::unordered_map
std::unordered_map<int, float> cache;
float value = cache[key];  // O(1) average

// Sorted data with frequent insertion → std::set | 有序数据且频繁插入 → std::set
std::set<int> sorted_data;
sorted_data.insert(42);  // O(log n)

// Small fixed-size collection → std::array | 小型固定大小集合 → std::array
std::array<float, 16> small_data;  // Stack allocated, cache-friendly
```

### Custom Data Structures | 自定义数据结构

```cpp
// Ring buffer for streaming data | 流数据的环形缓冲区
template<typename T, size_t N>
class RingBuffer {
private:
    std::array<T, N> buffer;
    size_t head = 0;
    size_t tail = 0;
    size_t count = 0;
    
public:
    bool push(const T& item) {
        if (count == N) return false;
        buffer[tail] = item;
        tail = (tail + 1) % N;
        count++;
        return true;
    }
    
    bool pop(T& item) {
        if (count == 0) return false;
        item = buffer[head];
        head = (head + 1) % N;
        count--;
        return true;
    }
    
    size_t size() const { return count; }
    bool empty() const { return count == 0; }
    bool full() const { return count == N; }
};
```

---

## Sparse Matrix Optimization | 稀疏矩阵优化

### Storage Formats | 存储格式

```cpp
// COO (Coordinate) format | COO（坐标）格式
struct COO {
    std::vector<int> rows;
    std::vector<int> cols;
    std::vector<float> values;
    int num_rows, num_cols;
};

// CSR (Compressed Sparse Row) format | CSR（压缩稀疏行）格式
struct CSR {
    std::vector<int> row_ptr;    // Size: num_rows + 1
    std::vector<int> col_idx;    // Size: nnz
    std::vector<float> values;   // Size: nnz
    int num_rows, num_cols;
};

// Convert COO to CSR (more efficient for SpMV)
// 将COO转换为CSR（对SpMV更高效）
CSR coo_to_csr(const COO& coo) {
    CSR csr;
    csr.num_rows = coo.num_rows;
    csr.num_cols = coo.num_cols;
    
    // Count non-zeros per row | 计算每行的非零元素
    std::vector<int> row_counts(coo.num_rows, 0);
    for (int row : coo.rows) {
        row_counts[row]++;
    }
    
    // Build row_ptr | 构建row_ptr
    csr.row_ptr.resize(coo.num_rows + 1);
    csr.row_ptr[0] = 0;
    for (int i = 0; i < coo.num_rows; i++) {
        csr.row_ptr[i+1] = csr.row_ptr[i] + row_counts[i];
    }
    
    // Fill col_idx and values | 填充col_idx和values
    csr.col_idx.resize(coo.values.size());
    csr.values.resize(coo.values.size());
    
    std::vector<int> current_pos = csr.row_ptr;
    for (size_t i = 0; i < coo.values.size(); i++) {
        int row = coo.rows[i];
        int pos = current_pos[row]++;
        csr.col_idx[pos] = coo.cols[i];
        csr.values[pos] = coo.values[i];
    }
    
    return csr;
}
```

### Sparse Matrix-Vector Multiplication | 稀疏矩阵向量乘法

```cpp
// SpMV with CSR format | 使用CSR格式的SpMV
void spmv_csr(const CSR& A, const float* x, float* y) {
    for (int i = 0; i < A.num_rows; i++) {
        float sum = 0.0f;
        for (int j = A.row_ptr[i]; j < A.row_ptr[i+1]; j++) {
            sum += A.values[j] * x[A.col_idx[j]];
        }
        y[i] = sum;
    }
}

// Parallel SpMV | 并行SpMV
void spmv_csr_parallel(const CSR& A, const float* x, float* y) {
    #pragma omp parallel for
    for (int i = 0; i < A.num_rows; i++) {
        float sum = 0.0f;
        for (int j = A.row_ptr[i]; j < A.row_ptr[i+1]; j++) {
            sum += A.values[j] * x[A.col_idx[j]];
        }
        y[i] = sum;
    }
}
```

**Performance**: 100-1000x faster than dense for sparse matrices  
**性能**: 对稀疏矩阵比稠密矩阵快100-1000倍

---

## Iterative Algorithm Acceleration | 迭代算法加速

### Conjugate Gradient Method | 共轭梯度法

```cpp
// Solve Ax = b for symmetric positive definite A
// 求解对称正定矩阵A的Ax = b
void conjugate_gradient(const CSR& A, const float* b, float* x, 
                       int max_iter, float tol) {
    int n = A.num_rows;
    std::vector<float> r(n), p(n), Ap(n);
    
    // r = b - Ax | r = b - Ax
    spmv_csr(A, x, r.data());
    for (int i = 0; i < n; i++) {
        r[i] = b[i] - r[i];
        p[i] = r[i];
    }
    
    float rsold = dot(r, r, n);
    
    for (int iter = 0; iter < max_iter; iter++) {
        // Ap = A * p
        spmv_csr(A, p.data(), Ap.data());
        
        float alpha = rsold / dot(p, Ap, n);
        
        // x = x + alpha * p
        // r = r - alpha * Ap
        for (int i = 0; i < n; i++) {
            x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        
        float rsnew = dot(r, r, n);
        
        if (sqrt(rsnew) < tol) break;
        
        float beta = rsnew / rsold;
        
        // p = r + beta * p
        for (int i = 0; i < n; i++) {
            p[i] = r[i] + beta * p[i];
        }
        
        rsold = rsnew;
    }
}
```

**Performance**: O(n) iterations vs O(n^3) for direct solve  
**性能**: O(n)次迭代 vs 直接求解的O(n^3)

### Multigrid Methods | 多重网格法

```cpp
// V-cycle multigrid | V循环多重网格
void multigrid_vcycle(Grid& grid, int level, int max_level) {
    if (level == max_level) {
        // Coarsest level: direct solve | 最粗层: 直接求解
        direct_solve(grid);
        return;
    }
    
    // Pre-smoothing | 预光滑
    for (int i = 0; i < 3; i++) {
        gauss_seidel_smooth(grid);
    }
    
    // Restrict to coarser grid | 限制到更粗网格
    Grid coarse = restrict_grid(grid);
    
    // Recursive call | 递归调用
    multigrid_vcycle(coarse, level + 1, max_level);
    
    // Prolongate correction | 延拓修正
    prolongate_correction(coarse, grid);
    
    // Post-smoothing | 后光滑
    for (int i = 0; i < 3; i++) {
        gauss_seidel_smooth(grid);
    }
}
```

**Performance**: O(n) complexity for elliptic PDEs  
**性能**: 椭圆型偏微分方程的O(n)复杂度

### Preconditioning | 预条件

```cpp
// Incomplete Cholesky preconditioner | 不完全Cholesky预条件
void preconditioned_cg(const CSR& A, const CSR& M, const float* b, 
                       float* x, int max_iter, float tol) {
    int n = A.num_rows;
    std::vector<float> r(n), z(n), p(n), Ap(n);
    
    // r = b - Ax
    spmv_csr(A, x, r.data());
    for (int i = 0; i < n; i++) {
        r[i] = b[i] - r[i];
    }
    
    // z = M^{-1} r (apply preconditioner)
    apply_preconditioner(M, r.data(), z.data());
    
    for (int i = 0; i < n; i++) {
        p[i] = z[i];
    }
    
    float rzold = dot(r, z, n);
    
    for (int iter = 0; iter < max_iter; iter++) {
        spmv_csr(A, p.data(), Ap.data());
        
        float alpha = rzold / dot(p, Ap, n);
        
        for (int i = 0; i < n; i++) {
            x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        
        if (norm(r, n) < tol) break;
        
        apply_preconditioner(M, r.data(), z.data());
        
        float rznew = dot(r, z, n);
        float beta = rznew / rzold;
        
        for (int i = 0; i < n; i++) {
            p[i] = z[i] + beta * p[i];
        }
        
        rzold = rznew;
    }
}
```

**Performance**: 10-100x fewer iterations with good preconditioner  
**性能**: 好的预条件可减少10-100倍迭代次数

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **Numerical Stability**: Use compensated summation and stable algorithms
   **数值稳定性**: 使用补偿求和和稳定算法

2. **Complexity**: Choose O(n log n) over O(n^2) when possible
   **复杂度**: 尽可能选择O(n log n)而非O(n^2)

3. **Data Structures**: Match structure to access pattern
   **数据结构**: 使结构匹配访问模式

4. **Sparse Matrices**: Use CSR format for 100-1000x speedup
   **稀疏矩阵**: 使用CSR格式获得100-1000倍加速

5. **Iterative Methods**: Preconditioning reduces iterations 10-100x
   **迭代方法**: 预条件减少10-100倍迭代次数

### Algorithm Selection Guide | 算法选择指南

```
Problem              | Naive        | Optimized      | Speedup
---------------------|--------------|----------------|--------
Sorting              | O(n^2)       | O(n log n)     | 1000x
Matrix multiply      | O(n^3)       | O(n^2.807)     | 10x
Convolution          | O(n^2)       | O(n log n)     | 100x
Linear system        | O(n^3)       | O(n) iterative | 1000x
Sparse SpMV          | O(n^2)       | O(nnz)         | 1000x
```

### Best Practices Checklist | 最佳实践清单

- [ ] Use numerically stable algorithms | 使用数值稳定的算法
- [ ] Analyze time and space complexity | 分析时间和空间复杂度
- [ ] Choose appropriate data structures | 选择适当的数据结构
- [ ] Use sparse formats for sparse data | 对稀疏数据使用稀疏格式
- [ ] Apply preconditioning to iterative solvers | 对迭代求解器应用预条件
- [ ] Consider algorithmic alternatives (FFT, Strassen, etc.) | 考虑算法替代方案
- [ ] Profile to identify algorithmic bottlenecks | 分析以识别算法瓶颈
- [ ] Validate numerical accuracy | 验证数值精度
- [ ] Document complexity assumptions | 记录复杂度假设
- [ ] Benchmark against theoretical limits | 与理论极限进行基准测试

---

**Next**: [Compiler Optimization](./07_compiler_optimization.md) | [编译器优化](./07_compiler_optimization.md)
