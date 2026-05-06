# HaLa WASM 构建指南

## 环境准备

### 1. 安装Emscripten

```bash
# 克隆emsdk
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk

# 安装最新版本
./emsdk install latest
./emsdk activate latest

# 设置环境变量
source ./emsdk_env.sh
```

### 2. 验证安装

```bash
emcc --version
# 应该显示类似: emcc (Emscripten gcc/clang-like replacement) 3.1.x
```

## 构建步骤

### 快速开始

```bash
cd wasm
make all
```

这将编译所有模块并生成 `dist/hala.js` 和 `dist/hala.wasm`。

### 构建选项

#### 发布版本（推荐）

```bash
make release
```

- 优化级别: -O3
- 启用闭包编译器
- 禁用断言
- 输出: `dist/hala.js`, `dist/hala.wasm`

#### 调试版本

```bash
make debug
```

- 优化级别: -O0
- 启用调试符号
- 启用断言和安全堆检查
- 输出: `dist/hala-debug.js`, `dist/hala-debug.wasm`

#### 大小优化版本

```bash
make size-opt
```

- 优化级别: -Os
- 最小化WASM大小
- 输出: `dist/hala-min.js`, `dist/hala-min.wasm`

#### SIMD优化版本

```bash
make simd
```

- 启用SIMD指令
- 需要浏览器支持WASM SIMD
- 输出: `dist/hala-simd.js`, `dist/hala-simd.wasm`

#### 多线程版本

```bash
make worker
```

- 启用WebWorker支持
- 使用SharedArrayBuffer
- 输出: `dist/hala-worker.js`, `dist/hala-worker.wasm`

### 单独模块构建

```bash
make numeric    # 仅数值计算模块
make linalg     # 仅线性代数模块
make stats      # 仅统计模块
make signal     # 仅信号处理模块
make image      # 仅图像处理模块
```

## 构建示例

```bash
make examples
```

这将：
1. 构建发布版本
2. 复制到所有示例目录
3. 示例可在浏览器中直接运行

## 运行测试

```bash
make test
```

需要Node.js环境。

## 清理

```bash
make clean
```

删除所有构建产物。

## 高级配置

### 自定义编译标志

编辑 `Makefile` 中的变量：

```makefile
# 添加自定义标志
CFLAGS += -DMY_CUSTOM_FLAG

# 修改优化级别
RELEASE_FLAGS = -O2  # 改为O2

# 添加额外的导出函数
EXPORTED_FUNCTIONS += "_my_custom_function"
```

### 调整内存限制

```makefile
WASM_FLAGS += -s INITIAL_MEMORY=64MB
WASM_FLAGS += -s MAXIMUM_MEMORY=512MB
```

### 启用更多优化

```makefile
# 链接时优化
RELEASE_FLAGS += -flto

# 向量化
RELEASE_FLAGS += -ftree-vectorize
```

## 常见问题

### 1. 编译错误：找不到头文件

确保 `CFLAGS` 中包含正确的include路径：

```makefile
CFLAGS = -I../csrc/include -I../csrc/core
```

### 2. 链接错误：未定义的符号

检查 `EXPORTED_FUNCTIONS` 是否包含所有需要导出的函数。

### 3. 运行时错误：内存不足

增加内存限制：

```makefile
WASM_FLAGS += -s ALLOW_MEMORY_GROWTH=1
```

### 4. SIMD版本在某些浏览器不工作

SIMD需要较新的浏览器版本：
- Chrome 91+
- Firefox 89+
- Safari 16.4+

### 5. Worker版本无法使用SharedArrayBuffer

需要设置正确的HTTP头：

```
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

## 性能优化建议

### 1. 使用发布版本

调试版本性能较差，生产环境使用发布版本。

### 2. 启用SIMD

如果目标浏览器支持，使用SIMD版本可获得显著加速。

### 3. 使用WebWorker

对于大规模计算，使用Worker版本可利用多核CPU。

### 4. 预分配内存

避免频繁的内存分配和释放：

```javascript
// 不好
for (let i = 0; i < 1000; i++) {
    const vec = Module.createVector(data);
    // ...
    vec.free();
}

// 好
const vec = Module.createVector(data);
for (let i = 0; i < 1000; i++) {
    // 重用vec
}
vec.free();
```

### 5. 批量操作

尽可能使用批量API而不是逐个元素操作。

## 部署

### Node.js

```javascript
const HaLa = require('./dist/hala.js');

HaLa().then(Module => {
    // 使用Module
});
```

### 浏览器

```html
<script src="dist/hala.js"></script>
<script>
    HaLa().then(Module => {
        // 使用Module
    });
</script>
```

### ES模块

```javascript
import HaLaModule from './dist/hala.js';

const Module = await HaLaModule();
```

### CDN部署

将 `dist/` 目录上传到CDN，确保 `.wasm` 文件可访问。

```html
<script src="https://cdn.example.com/hala/hala.js"></script>
```

## 文件大小

| 版本 | JS大小 | WASM大小 | 总大小 |
|------|--------|----------|--------|
| 发布版 | ~50KB | ~200KB | ~250KB |
| 调试版 | ~80KB | ~500KB | ~580KB |
| 大小优化 | ~40KB | ~150KB | ~190KB |
| SIMD版 | ~55KB | ~220KB | ~275KB |

*实际大小取决于包含的模块*

## 浏览器兼容性

| 浏览器 | 最低版本 | SIMD | Threads |
|--------|----------|------|---------|
| Chrome | 91+ | ✓ | ✓ |
| Firefox | 89+ | ✓ | ✓ |
| Safari | 15+ | 16.4+ | 15.2+ |
| Edge | 91+ | ✓ | ✓ |

## 许可证

与HaLa主项目相同。
