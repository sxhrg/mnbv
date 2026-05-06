# HaLa WASM API 文档

## 目录

- [核心API](#核心api)
- [向量操作](#向量操作)
- [矩阵操作](#矩阵操作)
- [统计函数](#统计函数)
- [信号处理](#信号处理)
- [图像处理](#图像处理)
- [工具函数](#工具函数)
- [错误处理](#错误处理)

---

## 核心API

### 模块加载

```javascript
// 加载WASM模块
const HaLa = require('./dist/hala.js');

HaLa().then(Module => {
    // 模块已加载，可以使用
    console.log(Module.version);
});

// 或使用async/await
const Module = await HaLa();
```

### 版本信息

```javascript
Module.version        // "1.0.0"
Module.wasmVersion    // "HaLa WASM 1.0.0"
```

### 内存管理

```javascript
// 清理所有分配的内存
Module.cleanup();
```

---

## 向量操作

### 创建和销毁

#### `createVector(data: number[]): HaLaVector`

创建向量对象。

```javascript
const vec = Module.createVector([1, 2, 3, 4, 5]);
console.log(vec.length);  // 5
console.log(vec.data);    // Float64Array
```

#### `destroyVector(vec: HaLaVector): void`

销毁向量并释放内存。

```javascript
Module.destroyVector(vec);
// 或
vec.free();
```

### 归约操作

#### `sum(vec: HaLaVector): number`

计算向量元素之和。

```javascript
const vec = Module.createVector([1, 2, 3, 4, 5]);
const result = Module.sum(vec);  // 15
vec.free();
```

**时间复杂度**: O(n)

#### `norm2(vec: HaLaVector): number`

计算向量的L2范数（欧几里得范数）。

```javascript
const vec = Module.createVector([3, 4]);
const norm = Module.norm2(vec);  // 5.0
vec.free();
```

**公式**: ||x||₂ = √(Σxᵢ²)

**时间复杂度**: O(n)

#### `dot(x: HaLaVector, y: HaLaVector): number`

计算两个向量的点积。

```javascript
const x = Module.createVector([1, 2, 3]);
const y = Module.createVector([4, 5, 6]);
const result = Module.dot(x, y);  // 32
x.free();
y.free();
```

**公式**: x·y = Σ(xᵢ × yᵢ)

**时间复杂度**: O(n)

**错误**: 如果向量长度不匹配，抛出异常

---

## 矩阵操作

### 创建和销毁

#### `createMatrix(rows: number, cols: number, data?: number[]): HaLaMatrix`

创建矩阵对象（行主序）。

```javascript
// 创建零矩阵
const mat = Module.createMatrix(3, 3);

// 创建并初始化
const mat2 = Module.createMatrix(2, 3, [1, 2, 3, 4, 5, 6]);
```

#### `destroyMatrix(mat: HaLaMatrix): void`

销毁矩阵并释放内存。

```javascript
Module.destroyMatrix(mat);
// 或
mat.free();
```

### 矩阵运算

#### 矩阵乘法

```javascript
// C = A × B
// A: m×k, B: k×n, C: m×n
const A = Module.createMatrix(2, 3, [1, 2, 3, 4, 5, 6]);
const B = Module.createMatrix(3, 2, [7, 8, 9, 10, 11, 12]);
const C = Module.matrixMultiply(A, B);
```

**时间复杂度**: O(m×n×k)

#### 矩阵转置

```javascript
const A = Module.createMatrix(2, 3, [1, 2, 3, 4, 5, 6]);
const AT = Module.matrixTranspose(A);
```

**时间复杂度**: O(m×n)

#### 矩阵求逆

```javascript
const A = Module.createMatrix(3, 3, [
    1, 2, 3,
    0, 1, 4,
    5, 6, 0
]);
const Ainv = Module.matrixInverse(A);
```

**时间复杂度**: O(n³)

**错误**: 如果矩阵奇异（不可逆），抛出异常

---

## 统计函数

### 描述统计

#### `mean(data: number[]): number`

计算均值。

```javascript
const data = [1, 2, 3, 4, 5];
const avg = Module.mean(data);  // 3.0
```

**公式**: μ = (Σxᵢ) / n

#### `variance(data: number[], ddof?: number): number`

计算方差。

```javascript
const data = [1, 2, 3, 4, 5];
const var1 = Module.variance(data, 0);  // 总体方差
const var2 = Module.variance(data, 1);  // 样本方差
```

**公式**: 
- 总体方差 (ddof=0): σ² = Σ(xᵢ - μ)² / n
- 样本方差 (ddof=1): s² = Σ(xᵢ - μ)² / (n-1)

**参数**:
- `data`: 数据数组
- `ddof`: 自由度修正（默认0）

#### `std(data: number[], ddof?: number): number`

计算标准差。

```javascript
const data = [1, 2, 3, 4, 5];
const sd = Module.std(data, 1);  // 样本标准差
```

**公式**: σ = √variance

### 相关性分析

#### 相关系数

```javascript
const x = [1, 2, 3, 4, 5];
const y = [2, 4, 5, 4, 5];
const corr = Module.correlation(x, y);
```

**公式**: r = cov(X,Y) / (σₓ × σᵧ)

**范围**: [-1, 1]

---

## 信号处理

### FFT（快速傅里叶变换）

#### 正向FFT

```javascript
const signal = [1, 2, 3, 4, 5, 6, 7, 8];
const result = Module.fftForward(signal);
// result = { real: [...], imag: [...] }
```

#### 逆向FFT

```javascript
const real = [8, -4, 0, 0, 0, 0, 0, -4];
const imag = [0, 2.414, 0, 0, 0, 0, 0, -2.414];
const result = Module.fftInverse(real, imag);
```

### 滤波器

#### 移动平均滤波

```javascript
const signal = [1, 2, 3, 4, 5, 6, 7, 8];
const windowSize = 3;
const filtered = Module.movingAverage(signal, windowSize);
```

#### 中值滤波

```javascript
const signal = [1, 5, 2, 8, 3, 9, 4];
const windowSize = 3;
const filtered = Module.medianFilter(signal, windowSize);
```

### 卷积

```javascript
const signal = [1, 2, 3, 4, 5];
const kernel = [0.25, 0.5, 0.25];
const result = Module.convolve(signal, kernel);
```

---

## 图像处理

### 图像滤波

#### 高斯模糊

```javascript
const image = [...];  // 2D数组
const sigma = 1.5;
const kernelSize = 5;
const blurred = Module.gaussianBlur(image, sigma, kernelSize);
```

#### Sobel边缘检测

```javascript
const image = [...];
const edges = Module.sobel(image);
```

### 图像变换

#### 直方图均衡化

```javascript
const image = [...];
const equalized = Module.histogramEqualization(image);
```

#### 阈值分割

```javascript
const image = [...];
const threshold = 128;
const binary = Module.threshold(image, threshold);

// 或使用Otsu自动阈值
const result = Module.thresholdOtsu(image);
// result = { threshold: 127, result: [...] }
```

---

## 工具函数

### 数组生成

#### `linspace(start: number, stop: number, num: number): number[]`

生成等间距数组。

```javascript
const arr = Module.linspace(0, 10, 11);
// [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10]
```

#### `zeros(length: number): number[]`

生成零数组。

```javascript
const arr = Module.zeros(5);
// [0, 0, 0, 0, 0]
```

#### `ones(length: number): number[]`

生成全1数组。

```javascript
const arr = Module.ones(5);
// [1, 1, 1, 1, 1]
```

#### `range(start: number, stop: number, step?: number): number[]`

生成范围数组。

```javascript
const arr = Module.range(0, 10, 2);
// [0, 2, 4, 6, 8]
```

---

## 错误处理

### 错误码

```javascript
enum HaLaErrorCode {
    SUCCESS = 0,
    NULL_POINTER = -1,
    INVALID_SIZE = -2,
    DIMENSION_MISMATCH = -3,
    MEMORY_ERROR = -4,
    SINGULAR_MATRIX = -5
}
```

### 检查状态

```javascript
try {
    Module.checkStatus(status);
} catch (err) {
    console.error('HaLa error:', err.message);
}
```

### 常见错误

#### 维度不匹配

```javascript
const x = Module.createVector([1, 2, 3]);
const y = Module.createVector([1, 2]);
try {
    Module.dot(x, y);  // 抛出异常
} catch (err) {
    console.error('Dimension mismatch');
}
```

#### 内存不足

```javascript
try {
    const huge = Module.createVector(Array(1e10).fill(0));
} catch (err) {
    console.error('Memory allocation failed');
}
```

---

## 性能提示

### 1. 重用向量对象

```javascript
// 不好
for (let i = 0; i < 1000; i++) {
    const vec = Module.createVector(data);
    const sum = Module.sum(vec);
    vec.free();
}

// 好
const vec = Module.createVector(data);
for (let i = 0; i < 1000; i++) {
    const sum = Module.sum(vec);
}
vec.free();
```

### 2. 批量操作

```javascript
// 不好
const results = data.map(x => {
    const vec = Module.createVector([x]);
    const result = Module.sum(vec);
    vec.free();
    return result;
});

// 好
const vec = Module.createVector(data);
const result = Module.sum(vec);
vec.free();
```

### 3. 及时释放内存

```javascript
function process(data) {
    const vec = Module.createVector(data);
    try {
        const result = Module.sum(vec);
        return result;
    } finally {
        vec.free();  // 确保释放
    }
}
```

---

## 类型定义

完整的TypeScript类型定义请参考 `src/bindings/hala.d.ts`。

### 基本类型

```typescript
interface HaLaVector {
    ptr: number;
    length: number;
    data: Float64Array;
    free(): void;
}

interface HaLaMatrix {
    ptr: number;
    rows: number;
    cols: number;
    data: Float64Array;
    free(): void;
}
```

---

## 示例

### 完整示例：线性回归

```javascript
async function linearRegression(x, y) {
    const Module = await HaLa();
    
    const n = x.length;
    const meanX = Module.mean(x);
    const meanY = Module.mean(y);
    
    // 计算斜率
    let numerator = 0;
    let denominator = 0;
    for (let i = 0; i < n; i++) {
        numerator += (x[i] - meanX) * (y[i] - meanY);
        denominator += (x[i] - meanX) ** 2;
    }
    const slope = numerator / denominator;
    const intercept = meanY - slope * meanX;
    
    // 计算R²
    const yPred = x.map(xi => slope * xi + intercept);
    const ssTot = y.reduce((sum, yi) => sum + (yi - meanY) ** 2, 0);
    const ssRes = y.reduce((sum, yi, i) => sum + (yi - yPred[i]) ** 2, 0);
    const rSquared = 1 - ssRes / ssTot;
    
    return { slope, intercept, rSquared };
}

// 使用
const x = [1, 2, 3, 4, 5];
const y = [2, 4, 5, 4, 5];
const result = await linearRegression(x, y);
console.log(result);
// { slope: 0.6, intercept: 2.2, rSquared: 0.5 }
```

---

## 浏览器兼容性

| 功能 | Chrome | Firefox | Safari | Edge |
|------|--------|---------|--------|------|
| 基础WASM | 91+ | 89+ | 15+ | 91+ |
| SIMD | 91+ | 89+ | 16.4+ | 91+ |
| Threads | 91+ | 89+ | 15.2+ | 91+ |

---

## 许可证

与HaLa主项目相同。
