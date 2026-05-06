# HaLa WebAssembly

HaLa的WebAssembly实现，使科学计算能力在浏览器中运行。

## 功能模块

### 核心计算模块
- **numeric**: 数值计算核心（BLAS1、归约、特殊函数）
- **linalg**: 线性代数基础（矩阵运算、分解）
- **stats**: 统计函数（描述统计、分布、回归）
- **signal**: 信号处理（FFT、滤波、卷积）
- **image**: 图像处理基础（滤波、变换、特征提取）

### JavaScript绑定
- TypeScript类型定义
- Promise包装异步操作
- 内存管理接口
- 错误处理

### 性能优化
- SIMD支持
- WebWorker并行计算
- SharedArrayBuffer共享内存
- 流式计算

## 构建

### 前置要求
```bash
# 安装Emscripten
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install latest
./emsdk activate latest
source ./emsdk_env.sh
```

### 编译WASM
```bash
cd wasm
make all          # 编译所有模块
make numeric      # 仅编译数值计算
make examples     # 编译示例
```

### 优化构建
```bash
make release      # 发布版本（优化大小）
make debug        # 调试版本
```

## 使用

### Node.js
```javascript
const HaLa = require('./dist/hala.js');

HaLa().then(Module => {
  // 创建向量
  const x = Module.createVector([1, 2, 3, 4, 5]);
  const y = Module.createVector([2, 3, 4, 5, 6]);
  
  // 计算点积
  const dot = Module.dot(x, y);
  console.log('Dot product:', dot);
  
  // 释放内存
  Module.destroyVector(x);
  Module.destroyVector(y);
});
```

### 浏览器
```html
<script src="dist/hala.js"></script>
<script>
  HaLa().then(Module => {
    const x = Module.createVector([1, 2, 3, 4, 5]);
    const sum = Module.sum(x);
    console.log('Sum:', sum);
    Module.destroyVector(x);
  });
</script>
```

### TypeScript
```typescript
import HaLaModule from './dist/hala';

async function main() {
  const HaLa = await HaLaModule();
  
  const x = HaLa.createVector([1, 2, 3, 4, 5]);
  const norm = HaLa.norm2(x);
  console.log('L2 norm:', norm);
  HaLa.destroyVector(x);
}
```

## API文档

详见 [API.md](./docs/API.md)

## 示例

- [在线计算器](./examples/calculator/): 基础数值计算
- [数据可视化](./examples/visualization/): 实时数据处理和绘图
- [交互式教程](./examples/tutorial/): 学习科学计算

## 性能

WASM版本相比纯JavaScript实现：
- 数值计算: 3-5x 加速
- 线性代数: 5-10x 加速
- FFT: 4-8x 加速
- 图像处理: 6-12x 加速

## 浏览器兼容性

- Chrome 91+
- Firefox 89+
- Safari 15+
- Edge 91+

SIMD需要：
- Chrome 91+ (默认启用)
- Firefox 89+ (默认启用)

## 许可证

与HaLa主项目相同
