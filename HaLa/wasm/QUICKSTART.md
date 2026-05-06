# HaLa WASM 快速入门

5分钟上手HaLa WebAssembly科学计算库。

## 安装

### 方式1: 从源码构建

```bash
# 1. 安装Emscripten
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install latest
./emsdk activate latest
source ./emsdk_env.sh

# 2. 构建HaLa WASM
cd /path/to/HaLa/wasm
make release

# 3. 输出在 dist/ 目录
ls dist/
# hala.js  hala.wasm
```

### 方式2: 使用预编译版本

```bash
# 复制预编译文件到你的项目
cp dist/hala.js your-project/
cp dist/hala.wasm your-project/
```

## 基础使用

### Node.js

```javascript
const HaLa = require('./hala.js');

async function main() {
    // 加载WASM模块
    const Module = await HaLa();
    
    // 创建向量
    const x = Module.createVector([1, 2, 3, 4, 5]);
    
    // 计算求和
    const sum = Module.sum(x);
    console.log('Sum:', sum);  // 15
    
    // 计算L2范数
    const norm = Module.norm2(x);
    console.log('Norm:', norm);  // 7.416...
    
    // 释放内存
    x.free();
}

main();
```

### 浏览器

```html
<!DOCTYPE html>
<html>
<head>
    <title>HaLa WASM Demo</title>
</head>
<body>
    <h1>HaLa WASM Demo</h1>
    <div id="output"></div>

    <script src="hala.js"></script>
    <script>
        HaLa().then(Module => {
            // 创建向量
            const x = Module.createVector([1, 2, 3, 4, 5]);
            const y = Module.createVector([5, 4, 3, 2, 1]);
            
            // 计算点积
            const dot = Module.dot(x, y);
            
            // 显示结果
            document.getElementById('output').innerHTML = 
                `Dot product: ${dot}`;
            
            // 清理
            x.free();
            y.free();
        });
    </script>
</body>
</html>
```

## 常用操作

### 向量操作

```javascript
const Module = await HaLa();

// 创建向量
const x = Module.createVector([1, 2, 3, 4, 5]);

// 求和
const sum = Module.sum(x);  // 15

// L2范数
const norm = Module.norm2(x);  // 7.416

// 点积
const y = Module.createVector([2, 3, 4, 5, 6]);
const dot = Module.dot(x, y);  // 70

// 清理
x.free();
y.free();
```

### 统计分析

```javascript
const data = [1.2, 2.3, 3.4, 4.5, 5.6];

// 均值
const mean = Module.mean(data);  // 3.4

// 标准差
const std = Module.std(data, 1);  // 1.72

// 方差
const variance = Module.variance(data, 1);  // 2.98
```

### 矩阵运算

```javascript
// 创建矩阵 (2x3)
const A = Module.createMatrix(2, 3, [
    1, 2, 3,
    4, 5, 6
]);

// 创建矩阵 (3x2)
const B = Module.createMatrix(3, 2, [
    7, 8,
    9, 10,
    11, 12
]);

// 矩阵乘法 C = A × B
const C = Module.matrixMultiply(A, B);

// 清理
A.free();
B.free();
C.free();
```

### 数据生成

```javascript
// 等间距数组
const x = Module.linspace(0, 10, 11);
// [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10]

// 零数组
const zeros = Module.zeros(5);
// [0, 0, 0, 0, 0]

// 全1数组
const ones = Module.ones(5);
// [1, 1, 1, 1, 1]

// 范围数组
const range = Module.range(0, 10, 2);
// [0, 2, 4, 6, 8]
```

## 实际示例

### 示例1: 数据分析

```javascript
async function analyzeData(data) {
    const Module = await HaLa();
    
    // 计算统计量
    const stats = {
        count: data.length,
        mean: Module.mean(data),
        std: Module.std(data, 1),
        min: Math.min(...data),
        max: Math.max(...data)
    };
    
    // 计算L2范数
    const vec = Module.createVector(data);
    stats.norm = Module.norm2(vec);
    vec.free();
    
    return stats;
}

// 使用
const data = [12.5, 15.3, 18.7, 14.2, 16.8];
const stats = await analyzeData(data);
console.log(stats);
```

### 示例2: 信号处理

```javascript
async function processSignal() {
    const Module = await HaLa();
    
    // 生成正弦信号
    const n = 100;
    const t = Module.linspace(0, 2 * Math.PI, n);
    const signal = t.map(x => Math.sin(5 * x));
    
    // 添加噪声
    const noisy = signal.map(x => 
        x + (Math.random() - 0.5) * 0.3
    );
    
    // 计算信噪比
    const signalPower = Module.mean(
        signal.map(x => x * x)
    );
    const noisePower = Module.mean(
        noisy.map((x, i) => (x - signal[i]) ** 2)
    );
    const snr = 10 * Math.log10(signalPower / noisePower);
    
    console.log('SNR:', snr.toFixed(2), 'dB');
}
```

### 示例3: 线性回归

```javascript
async function linearRegression(x, y) {
    const Module = await HaLa();
    
    const n = x.length;
    const meanX = Module.mean(x);
    const meanY = Module.mean(y);
    
    // 计算斜率和截距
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
    const ssTot = y.reduce((sum, yi) => 
        sum + (yi - meanY) ** 2, 0
    );
    const ssRes = y.reduce((sum, yi, i) => 
        sum + (yi - yPred[i]) ** 2, 0
    );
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

## 性能优化技巧

### 1. 重用向量对象

```javascript
// ❌ 不好 - 频繁创建/销毁
for (let i = 0; i < 1000; i++) {
    const vec = Module.createVector(data);
    const sum = Module.sum(vec);
    vec.free();
}

// ✅ 好 - 重用对象
const vec = Module.createVector(data);
for (let i = 0; i < 1000; i++) {
    const sum = Module.sum(vec);
}
vec.free();
```

### 2. 批量操作

```javascript
// ❌ 不好 - 逐个处理
const results = data.map(x => {
    const vec = Module.createVector([x]);
    const result = Module.sum(vec);
    vec.free();
    return result;
});

// ✅ 好 - 批量处理
const vec = Module.createVector(data);
const result = Module.sum(vec);
vec.free();
```

### 3. 使用try-finally确保清理

```javascript
function safeCompute(data) {
    const vec = Module.createVector(data);
    try {
        return Module.sum(vec);
    } finally {
        vec.free();  // 确保释放
    }
}
```

## 运行示例

### 在线计算器

```bash
cd examples/calculator
python -m http.server 8080
# 访问 http://localhost:8080
```

### 数据可视化

```bash
cd examples/visualization
python -m http.server 8080
# 访问 http://localhost:8080
```

### 交互式教程

```bash
cd examples/tutorial
python -m http.server 8080
# 访问 http://localhost:8080
```

## 运行测试

```bash
# 单元测试
make test

# 性能基准测试
node tests/benchmark.js
```

## 常见问题

### Q: WASM文件加载失败？

确保 `.wasm` 文件与 `.js` 文件在同一目录，且服务器正确设置MIME类型：

```
application/wasm
```

### Q: 内存不足错误？

增加内存限制或使用 `ALLOW_MEMORY_GROWTH=1` 编译选项。

### Q: 性能不如预期？

1. 使用发布版本（`make release`）
2. 启用SIMD（`make simd`）
3. 避免频繁的内存分配
4. 使用批量操作

### Q: 如何在TypeScript中使用？

```typescript
import HaLaModule from './hala';

async function main() {
    const Module = await HaLaModule();
    const x = Module.createVector([1, 2, 3]);
    const sum = Module.sum(x);
    x.free();
}
```

## 更多资源

- **完整API文档**: [docs/API.md](docs/API.md)
- **构建指南**: [docs/BUILD.md](docs/BUILD.md)
- **项目总结**: [PROJECT_SUMMARY.md](PROJECT_SUMMARY.md)
- **示例代码**: [examples/](examples/)

## 获取帮助

- 查看示例代码
- 阅读API文档
- 运行测试了解用法
- 查看源代码注释

---

**开始使用HaLa WASM，享受高性能科学计算！** 🚀
