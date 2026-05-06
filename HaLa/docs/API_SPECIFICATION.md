# HaLa API Specification

本文档定义清理后 HaLa 的接口边界，目标不是描述所有历史设想，而是约束当前仓库的真实公共契约。

## 1. 公共接口范围

HaLa 当前唯一明确的公共接口层是 `src/hala/` 这个 Python 包。

对外可视为稳定入口的内容包括：

- `hala` 包根与其子模块
- `hala.cli.main:main`
- `hala.core.config`
- `hala.core.backend`

以下内容属于内部实现，不承诺直接稳定：

- `hala._bindings`
- `hala._c_bridge`
- `hala.backends.*`
- `csrc/`、`rsrc/`、`zigsrc/` 中的具体文件路径与符号组织

## 2. 后端模型

### 2.1 用户可选后端

当前配置层只保留两种后端偏好：

- `python`
- `auto`

其中：

- `python` 表示只使用 Python 表层执行
- `auto` 表示优先使用 Python API，并在可用时接入原生加速

### 2.2 原生加速的真实含义

原生加速不是“第二套语言前端”，而是 Python 表层之下的实现路线：

- C ABI：`hala._c_bridge` -> `hala_c`
- pybind11：`_hala_core`
- Rust：`hala-py` / PyO3 扩展
- Zig：仅作为实验性可选实现

Julia 已不再属于支持的后端或前端。

## 3. 命名与模块规则

### 3.1 Python 层

- `src/hala/<domain>/`
  - 存放面向用户的领域 API
  - 可以包含纯 Python 实现或回退实现
- `src/hala/core/`
  - 只保留配置、后端调度等真正公共的核心辅助逻辑
- `src/hala/backends/`
  - 只存放内部桥接与装载代码

### 3.2 原生层

- `csrc/core/`
  - 放共享基础运行时
- `csrc/<domain>/`
  - 放主线 C/C++ 领域实现
- `csrc/legacy/`
  - 只放历史兼容代码
- `rsrc/hala-*/`
  - 放 Rust 领域 crate
- `zigsrc/src/<domain>/`
  - 放 Zig 实验模块

## 4. 新代码放置规则

### 4.1 应该放进 Python 的内容

- 公共 API 组织
- CLI 和交互逻辑
- 参数校验
- 纯 Python 回退实现
- 原生层不可用时的兼容逻辑

### 4.2 应该放进 C/C++ 或 Rust 的内容

- 计算密集型数值内核
- 可复用的底层数据结构与算子
- 需要明确性能收益的算法实现

在 Python 与原生实现重复时，优先保留原生实现，Python 侧退回到包装、调度或回退角色。

## 5. 兼容性规则

### 5.1 兼容层

`csrc/legacy/` 被视为兼容层而不是推荐扩展点。

新增功能不得直接扩展 `csrc/legacy/`，除非目的就是维持已有 ABI 表面不破裂。

### 5.2 文档与接口同步

任何新增或删除的公开入口，需要同步更新：

- `README.md`
- `docs/PROJECT_MAP.md`
- 本文档

## 6. 测试规则

- `tests/` 优先覆盖公共 Python API
- 原生层测试放在 `csrc/tests/` 或各自语言工具链的测试体系中
- 示例脚本位于 `examples/`，只作为演示，不承担接口定义职责

## 7. 当前结论

HaLa 现在是：

- 一个以 Python 作为用户入口的仓库
- 一个以 C/C++ 为主线原生实现的底层系统
- 一个保留 Rust 扩展能力的高性能分支
- 一个保留 Zig 试验空间但不承诺稳定的实验层

这就是当前应被维护和继续收敛的 API 边界。
