# HaLa Architecture Deep Dive

本文档解释清理后 HaLa 仓库的真实结构、调用路径和保留理由。

## 1. 为什么必须收口

HaLa 的复杂度不只是因为目标宏大，更因为仓库曾经长期并行承载多条路线：

- 不同时间写下的多版开发计划
- 同一能力的多语言重复实现
- 多个 AI / 多个开发主体留下的重叠目录
- 已经失效但仍然躺在仓库里的中间文件、临时导出物和试验残片

如果不先收口，仓库会同时呈现为：

- 一个 Python 包
- 一个 C 大杂烩
- 一个 Rust workspace
- 一个 Zig 试验场
- 一个已经不再继续的 Julia 前端

这种状态最大的问题不是“代码跑不跑”，而是任何人都无法判断哪一层才是真正主线。

## 2. 当前保留的架构判断

清理后，HaLa 被定义为一套四层结构。

### 2.1 第 1 层：公共 Python 表面

位置：

- `src/hala/`

职责：

- 提供用户入口
- 组织各领域模块
- 提供 CLI 与交互层
- 在原生后端不可用时承担回退实现

说明：

Python 仍然是用户接触 HaLa 的第一入口，但它不再被定义为“所有算法都必须在 Python 里复制一遍”的实现层。

### 2.2 第 2 层：主线 C / C++ 实现

位置：

- `csrc/core/`
- `csrc/linalg/`
- `csrc/fft/`
- `csrc/ode/`
- `csrc/optim/`
- `csrc/signal/`
- `csrc/image/`
- `csrc/stats/`
- `csrc/sparse/`
- `csrc/special/`
- `csrc/audio/`

职责：

- 承担主线底层实现
- 提供顶层 `CMakeLists.txt` 所构建的原生库
- 构成 `hala_c` 动态库的主要来源

说明：

这一层是当前仓库最明确、最适合继续扩展的底层主线。后续新增数值内核、算子和系统级实现，优先进入这里。

### 2.3 第 2.5 层：历史 C 兼容层

位置：

- `csrc/legacy/`

职责：

- 保留历史大颗粒 C 代码
- 维持当前 Python ctypes 表面仍需使用的旧符号

说明：

这层存在的原因是兼容，不是主推。它被保留下来，是因为直接删除会破坏现有 Python 调用面；但它已经被明确标成 `legacy`，不再伪装成当前主线。

### 2.4 第 3 层：Rust 扩展层

位置：

- `rsrc/`

职责：

- 提供按领域拆分的 Rust crate
- 通过 `hala-py` 向 Python 暴露能力
- 通过 `hala-csrc-ffi` 与 C 层互通

说明：

Rust 是保留的第二条高性能实现路线。它和 C/C++ 的关系不是“谁取代谁”，而是为未来提供更现代的实现载体。

### 2.5 第 4 层：Zig 实验层

位置：

- `zigsrc/`

职责：

- 承担实验性内核或加速尝试

说明：

Zig 不再承担主契约角色。它可以继续存在，但不能再让仓库看起来像“又有一套平行产品正在秘密发展”。

## 3. 顶层构建关系

### 3.1 Python 打包

- `pyproject.toml`
  - 定义 Python 包元数据
- `setup.py`
  - 通过顶层 `CMakeLists.txt` 构建扩展

这意味着 Python 打包不是单独维护第二套构建图，而是复用统一原生构建入口。

### 3.2 C / C++ 构建

- `CMakeLists.txt`
  - 仓库级构建图
  - 组合 `csrc/core`、各领域 C/C++ 子库、`csrc/legacy`
  - 条件接入 Rust / Zig

### 3.3 Rust 构建

- `Cargo.toml`
  - Rust workspace 根
- `rsrc/hala-*`
  - 对应各领域 crate

### 3.4 本地快捷入口

- `Makefile`
  - 给出统一调用方式

## 4. 真实调用路径

### 4.1 纯 Python 路径

`hala.<domain>` -> Python 实现 -> 返回结果

适用场景：

- 原生层不存在
- 原生层未编译
- 该能力当前只有 Python 版本

### 4.2 ctypes 路径

`hala.<domain>` -> `hala._c_bridge` -> `hala_c` -> `csrc/core` + `csrc/<domain>` / `csrc/legacy`

这是当前最重要的原生兼容调用路径之一。

### 4.3 pybind11 路径

`hala` -> `_hala_core` -> `csrc/bindings/hala_bindings.cpp` -> C/C++ 主线库

### 4.4 Rust 路径

`hala` -> Rust 扩展 / `hala-py` -> 对应 Rust crate

## 5. 扫描后发现的主要重复模式

### 5.1 同能力多路线并存

常见模式是：

- Python 纯实现
- 旧 `csrc/src` 大颗粒 C 实现
- 新的 `csrc/<domain>` 聚焦实现
- `rsrc/` 对应 Rust crate
- `zigsrc/` 试验版本

这种多路线并存，在研究阶段可以接受，但在仓库层面必须有主次。

### 5.2 规划文档多版本冲突

仓库里曾同时存在：

- 旧开发计划
- 新开发计划
- 导出文档解压目录
- 中途改写后的计划碎片

这些内容会让“计划”与“代码结构”互相背离。

### 5.3 未接入主链的 Python helper

`src/hala/core/` 里曾堆积多份与数值、表达式、插值、积分等相关的 helper，但它们没有形成统一入口，也没有成为公共 API 的稳定组成部分，因此只会制造重复感。

## 6. 本轮清理决定

### 6.1 删除

- Julia 路线目录
- 临时导出物与中间文件
- 明显无意义的写文件测试和生成残片
- 未接入主链的重复 Python helper

### 6.2 保留但改名

- 原来的 `csrc/src/` 改为 `csrc/legacy/`

### 6.3 保留但降级

- `zigsrc/` 保留为实验层
- `csrc/legacy/` 保留为兼容层

### 6.4 保留为主线

- `src/hala/`
- `csrc/`
- `rsrc/`

## 7. 为什么没有直接把 Python 全部砍掉

用户要求尽量少依赖 Python、更多依赖 C / C++ / Rust / Java 一类高效率语言，这个方向是对的，但 HaLa 当前仓库的现实是：

- 测试和示例主要围绕 Python API
- 用户入口已经稳定地长在 `src/hala/`
- `_c_bridge.py` 和 `_bindings.py` 已经成为跨语言胶水

因此当前合理做法不是“删掉 Python”，而是：

- 保留 Python 作为 API 与编排层
- 停止在 Python 里继续复制新的底层实现
- 新的性能关键实现优先进入 C/C++ 或 Rust

## 8. 当前仍然存在的风险

- 很多领域模块仍然是 Python 壳加不完全的原生实现
- Rust 与 Zig 的覆盖度并不一致
- `csrc/legacy/` 仍然承担了一部分历史 ABI 负担
- 仓库已经更整洁，但不等于每条功能链都已经打通

## 9. 继续演进的正确方向

- 把新增低层能力优先落进 `csrc/` 或 `rsrc/`
- 逐步缩小 `csrc/legacy/` 的职责
- 保持 `src/hala/` 只承担公共表面、桥接和回退逻辑
- 不再重新引入新的平行语言前端路线

这才是让 HaLa 逐渐收敛成“一个整体”的方式。
