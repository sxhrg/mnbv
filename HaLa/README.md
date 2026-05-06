# HaLa

HaLa 是一个面向科学计算、数值分析、符号计算与仿真的长期仓库，目标是逐步形成可对标 MATLAB / Mathematica 类工作流的平台。

这次整理之后，仓库不再同时宣称多条互相竞争的产品路线，而是明确收敛为一条现实可读的主干：

- `src/hala/`：公共 Python API、CLI、交互入口和纯 Python 回退实现
- `csrc/`：当前主线原生实现，采用 C11 / C++17
- `csrc/legacy/`：保留的历史大颗粒 C 兼容层，继续服务现有 ctypes ABI
- `rsrc/`：Rust workspace，以及通过 `hala-py` 暴露给 Python 的绑定
- `zigsrc/`：实验性 Zig 加速层，不再承担主接口契约
- `tests/`：围绕公共 Python 表面的回归测试
- `examples/`：面向用户的示例脚本
- `docs/`：当前有效的结构与接口文档

## 顶层入口

- `CMakeLists.txt`：统一原生构建入口，负责 C/C++ 主干，并按条件接入 Rust / Zig
- `Cargo.toml`：Rust workspace 根
- `pyproject.toml`：Python 包元数据
- `setup.py`：通过顶层 CMake 构建 Python 扩展
- `Makefile`：本地混合构建的快捷入口

## 当前定位

HaLa 现在应当被理解为：

- Python 负责 API 组织、交互层和回退逻辑
- C / C++ 负责主要原生计算实现
- Rust 是第二条保留的高性能实现路线
- Zig 仅作为实验层存在

后续新增的低层实现，应优先进入 `csrc/` 或 `rsrc/`，而不是继续在 Python 侧复制一套平行实现。

## 构建

开发安装：

```bash
pip install -e ".[dev]"
```

只构建 C / C++：

```bash
cmake -S . -B build -DHALA_BUILD_PYTHON=OFF -DHALA_BUILD_RUST=OFF -DHALA_BUILD_ZIG=OFF
cmake --build build --config Release
```

构建 Python 扩展：

```bash
pip install -e .
```

## 本轮整理做了什么

- 删除 Julia 路线和对应目录
- 把旧的 `csrc/src/` 明确收口为 `csrc/legacy/`
- 删除临时导出物、生成残片、无意义测试写文件和空旧构建目录
- 清掉 `src/hala/core/` 中未接入主链的重复 helper
- 修正文档与构建描述，使仓库结构和磁盘现实一致

## 说明

本仓库经过这轮清理后，目标不是“立刻完整可运行”，而是先让它成为一个结构清晰、主干明确、便于继续收敛的项目。
