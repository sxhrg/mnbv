# HaLa Project Map

本文档描述清理后的 HaLa 仓库主干，以及各目录之间的真实关系。

## 1. 主干结构

- `src/hala/`
  - 对外公共 Python 包
  - 负责 API 组织、CLI、模块懒加载、配置与回退实现
- `csrc/`
  - 当前主线原生实现
  - `core/` 提供数组、类型、内存、广播、elementwise、reduce、matmul 等基础运行时
  - `linalg/`、`fft/`、`ode/`、`optim/`、`signal/`、`image/`、`stats/`、`sparse/`、`special/` 提供按领域拆分的 C/C++ 算法库
  - `legacy/` 保留历史大颗粒 C 实现，用于兼容现有 Python ctypes 调用面
  - `bindings/` 提供 pybind11 绑定入口
  - `include/` 提供 C 头文件
- `rsrc/`
  - Rust workspace
  - 每个 `hala-*` crate 对应一个领域实现或桥接模块
  - `hala-py` 负责 PyO3 暴露
  - `hala-csrc-ffi` 负责与 C 层对接
- `zigsrc/`
  - Zig 实验层
  - 只保留为可选加速方向，不再作为主 API 路线
- `tests/`
  - 针对公共 Python API 的回归测试
- `examples/`
  - 展示 API 用法，不定义架构
- `docs/`
  - 当前有效的结构、架构、接口说明
  - `FILE_RELATIONS.md` 记录全树文件与所属层的逐项索引

## 2. 顶层文件关系

- `README.md`
  - 项目入口说明
  - 面向仓库读者说明当前主干
- `CMakeLists.txt`
  - 顶层 C/C++ 构建图
  - 负责主线 C/C++ 库，并在条件满足时接入 Rust / Zig
- `Cargo.toml`
  - Rust workspace 根
- `pyproject.toml`
  - Python 包元数据
- `setup.py`
  - 通过顶层 CMake 构建 Python 扩展
- `Makefile`
  - 对顶层 CMake / Cargo / Zig build 的快捷封装

## 3. Python 层关系

### 3.1 入口层

- `src/hala/__init__.py`
  - 包根入口
  - 负责懒加载各领域子包
- `src/hala/cli/main.py`
  - 命令行入口
- `src/hala/core/config.py`
  - 全局配置模型
- `src/hala/core/backend.py`
  - Python 解释执行后端管理
- `src/hala/_bindings.py`
  - 探测原生后端可用性
- `src/hala/_c_bridge.py`
  - 通过 ctypes 调用 `hala_c` 动态库
- `src/hala/backends/_clib.py`
  - 低层 C 共享库加载与签名定义

### 3.2 领域层

`src/hala/` 下的领域目录，例如 `numeric/`、`symbolic/`、`signal/`、`image/`、`control/`、`simulate/`、`fem/`、`finance/`、`robotics/`、`physics/`、`optim/`、`linalg/`、`ode/`、`stats/`、`ml/`、`dl/`、`graph/`、`geometry/`、`comm/`、`circuit/`、`audio/`、`cv/`、`parallel/`、`visualization/`、`text/`、`notebook/` 等，统一扮演以下角色：

- 面向用户的 Python API 表面
- 纯 Python 算法或回退逻辑
- 在可用时通过 `_c_bridge.py`、`_bindings.py` 或 Rust 扩展接入原生实现

## 4. 原生层关系

### 4.1 C / C++

- `csrc/core/`
  - 统一底层运行时
  - 是多数 C/C++ 子库共享的基础层
- `csrc/<domain>/`
  - 按领域拆分的主线原生实现
  - 被顶层 `CMakeLists.txt` 组合为多个静态库，并进一步聚合为 `hala_c`
- `csrc/legacy/`
  - 历史 C 代码集合
  - 保留原因不是“推荐继续扩展”，而是当前 Python ctypes ABI 仍依赖其中一部分符号
- `csrc/bindings/hala_bindings.cpp`
  - pybind11 扩展入口
- `csrc/include/`
  - 公共头文件
- `csrc/tests/`
  - 原生层测试

### 4.2 Rust

- `rsrc/hala-common/`
  - Rust 公共基础设施
- `rsrc/hala-csrc-ffi/`
  - Rust 到 C 层的 FFI 桥
- `rsrc/hala-py/`
  - Rust 到 Python 的 PyO3 暴露
- 其余 `rsrc/hala-*`
  - 对应各领域的 Rust crate
  - 与 Python 层形成“高性能实现 + Python API 暴露”的关系

### 4.3 Zig

- `zigsrc/build.zig`
  - Zig 构建入口
- `zigsrc/src/exports.zig` / `exports_shared.zig`
  - Zig 导出入口
- `zigsrc/src/<domain>/`
  - 按领域组织的实验模块

## 5. 实际调用路径

### 5.1 Python-only

`hala.<domain>` -> 纯 Python 实现 -> 返回结果

### 5.2 Python 到 C ABI

`hala.<domain>` -> `hala._c_bridge` -> `hala_c` 动态库 -> `csrc/core` + `csrc/<domain>` / `csrc/legacy`

### 5.3 Python 到 pybind11

`hala` -> `hala._bindings` -> `_hala_core` -> `csrc/bindings/hala_bindings.cpp` -> 顶层 C/C++ 库

### 5.4 Python 到 Rust

`hala` -> `hala._bindings` / Rust 扩展 -> `rsrc/hala-py` -> 对应 Rust crate

## 6. 本轮清理的结构决策

- 删除 Julia 路线，不再保留第二套语言前端承诺
- 明确 `csrc/legacy/` 只是兼容层，不再假装它与主线 `csrc/` 同级竞争
- 删除明显的临时导出物、生成残片、写文件测试垃圾和空旧构建目录
- 删除 `src/hala/core/` 中未接入主链的重复 helper 文件
- 保留 Python 作为用户入口，但新增底层能力应优先进入 C/C++ 或 Rust

## 7. 后续放置规则

- 新的公共接口放进 `src/hala/`
- 新的高性能内核优先放进 `csrc/` 或 `rsrc/`
- 只有在确实是实验性质时才进入 `zigsrc/`
- 旧版本兼容代码只能进入 `csrc/legacy/`，不能再回流到主线结构
