# HaLa构建和CI/CD文档

## 概述

HaLa项目提供完整的跨平台构建系统和CI/CD流程，支持Windows、Linux和macOS平台。

## 构建系统

### 快速开始

#### Linux/macOS
```bash
# 完整构建
./scripts/build-linux.sh all

# 或分步执行
./scripts/build-linux.sh configure
./scripts/build-linux.sh build
./scripts/build-linux.sh test
./scripts/build-linux.sh install
```

#### Windows
```cmd
REM 完整构建
scripts\build-windows.bat all

REM 或分步执行
scripts\build-windows.bat configure
scripts\build-windows.bat build
scripts\build-windows.bat test
scripts\build-windows.bat install
```

### Python构建脚本

使用跨平台Python脚本：

```bash
python scripts/build.py --config Release --tests --python --rust
```

参数说明：
- `--config`: 构建配置 (Debug/Release/RelWithDebInfo)
- `--tests`: 构建测试
- `--python`: 构建Python绑定
- `--rust`: 构建Rust模块
- `--zig`: 构建Zig模块
- `--shared`: 构建共享库
- `--avx2`: 启用AVX2优化
- `--jobs`: 并行任务数

### CMake配置选项

| 选项 | 默认值 | 说明 |
|------|--------|------|
| `HALA_BUILD_TESTS` | ON | 构建C/C++测试 |
| `HALA_BUILD_PYTHON` | OFF | 构建Python绑定 |
| `HALA_BUILD_RUST` | ON | 构建Rust模块 |
| `HALA_BUILD_ZIG` | ON | 构建Zig模块 |
| `HALA_BUILD_SHARED` | ON | 构建共享库 |
| `HALA_BUILD_LEGACY_RUNTIME` | ON | 构建遗留运行时 |
| `HALA_BUILD_NUMERIC_BENCHMARKS` | ON | 构建性能基准测试 |
| `HALA_ENABLE_AVX2` | ON | 启用AVX2指令集 |
| `HALA_ENABLE_AVX512` | OFF | 启用AVX-512指令集 |
| `HALA_WITH_TRUSTED_BLAS` | OFF | 构建BLAS对比测试 |

### 依赖管理

#### vcpkg
```bash
# 安装vcpkg
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
./bootstrap-vcpkg.sh  # Linux/macOS
.\bootstrap-vcpkg.bat  # Windows

# 使用vcpkg构建
cmake -B build -DCMAKE_TOOLCHAIN_FILE=/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake
```

#### Conan
```bash
# 安装依赖
conan install . --build=missing

# 构建
cmake -B build -DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake
cmake --build build
```

## CI/CD流程

### GitHub Actions工作流

#### 持续集成 (.github/workflows/ci.yml)

自动触发条件：
- 推送到main/master/develop分支
- Pull Request到main/master/develop分支
- 手动触发

包含的任务：
1. **代码质量检查**
   - clang-tidy静态分析
   - cppcheck代码检查

2. **多平台构建**
   - Linux (gcc/clang, Debug/Release)
   - Windows (MSVC, Debug/Release)
   - macOS (clang, Debug/Release)

3. **Python Wheel构建**
   - 支持Python 3.9-3.12
   - 多平台wheel包

4. **代码覆盖率**
   - 使用lcov生成覆盖率报告
   - 上传到Codecov

5. **性能基准测试**
   - 运行benchmark_dense_core
   - 性能回归检测

6. **Sanitizer测试**
   - AddressSanitizer (内存错误)
   - UndefinedBehaviorSanitizer (未定义行为)
   - ThreadSanitizer (线程竞争)

#### 发布流程 (.github/workflows/release.yml)

触发条件：
- 推送版本标签 (v*.*.*)
- 手动触发

发布步骤：
1. **创建GitHub Release**
   - 自动生成changelog
   - 创建release页面

2. **构建发布包**
   - Linux: tar.gz
   - Windows: zip + 安装程序
   - macOS: tar.gz

3. **发布到PyPI**
   - 构建所有平台的wheel
   - 自动上传到PyPI

4. **Windows安装程序**
   - 使用NSIS创建安装程序
   - 上传到GitHub Release

### 本地测试CI流程

```bash
# 运行静态分析
clang-tidy --checks='-*,readability-*,performance-*,bugprone-*' csrc/**/*.c

# 运行cppcheck
cppcheck --enable=warning,performance,portability csrc/

# 构建并测试
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DHALA_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure

# 生成覆盖率报告
cmake -B build -DCMAKE_C_FLAGS="--coverage" -DCMAKE_CXX_FLAGS="--coverage"
cmake --build build
ctest --test-dir build
lcov --capture --directory build --output-file coverage.info
lcov --remove coverage.info '/usr/*' '*/tests/*' --output-file coverage.info
genhtml coverage.info --output-directory coverage-report
```

## 打包和分发

### Python Wheel

```bash
# 构建wheel
python -m build --wheel

# 安装wheel
pip install dist/hala-*.whl

# 上传到PyPI
twine upload dist/*.whl
```

### 便携版打包

#### Linux/macOS
```bash
./scripts/build-linux.sh all
./scripts/build-linux.sh package
# 生成: hala-linux-x64.tar.gz
```

#### Windows
```cmd
scripts\build-windows.bat all
scripts\build-windows.bat package
REM 生成: hala-windows-x64.zip
```

### Windows安装程序

```cmd
REM 安装NSIS
choco install nsis

REM 构建安装程序
makensis installer\windows\installer.nsi
REM 生成: installer\windows\HaLa-Setup.exe
```

## 版本管理

### 语义化版本

HaLa遵循[语义化版本](https://semver.org/)规范：

- **主版本号**：不兼容的API变更
- **次版本号**：向后兼容的功能新增
- **修订号**：向后兼容的问题修正

### 发布流程

1. **更新版本号**
   ```bash
   # 更新CMakeLists.txt
   project(HaLa VERSION 0.2.0 ...)
   
   # 更新setup.py
   version="0.2.0"
   ```

2. **更新CHANGELOG.md**
   ```markdown
   ## [0.2.0] - 2024-04-17
   ### Added
   - 新功能描述
   
   ### Changed
   - 变更描述
   
   ### Fixed
   - 修复描述
   ```

3. **创建Git标签**
   ```bash
   git tag -a v0.2.0 -m "Release version 0.2.0"
   git push origin v0.2.0
   ```

4. **GitHub Actions自动发布**
   - 构建所有平台的包
   - 创建GitHub Release
   - 上传到PyPI

## 性能优化

### 增量编译

```bash
# 使用ccache加速编译
export CC="ccache gcc"
export CXX="ccache g++"
cmake -B build
```

### 并行构建

```bash
# 使用所有CPU核心
cmake --build build --parallel $(nproc)

# 或指定核心数
cmake --build build --parallel 8
```

### Ninja构建器

```bash
# Ninja比Make更快
cmake -B build -G Ninja
ninja -C build
```

## 故障排除

### 常见问题

1. **CMake找不到编译器**
   ```bash
   # 设置编译器环境变量
   export CC=/usr/bin/gcc
   export CXX=/usr/bin/g++
   ```

2. **Python绑定构建失败**
   ```bash
   # 安装pybind11
   pip install pybind11
   ```

3. **Rust模块构建失败**
   ```bash
   # 更新Rust工具链
   rustup update stable
   ```

4. **Windows MinGW构建问题**
   ```cmd
   REM 使用串行构建
   set HALA_CMAKE_BUILD_PARALLEL=1
   ```

### 调试构建

```bash
# 启用详细输出
cmake -B build -DCMAKE_VERBOSE_MAKEFILE=ON
cmake --build build --verbose

# 保留临时文件
cmake -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

## 贡献指南

### 提交前检查

```bash
# 运行所有测试
ctest --test-dir build --output-on-failure

# 检查代码格式
clang-format -i csrc/**/*.c csrc/**/*.cpp

# 运行静态分析
clang-tidy csrc/**/*.c
```

### Pull Request流程

1. Fork项目
2. 创建功能分支
3. 提交变更
4. 运行测试
5. 创建Pull Request
6. 等待CI通过
7. 代码审查
8. 合并

## 参考资源

- [CMake文档](https://cmake.org/documentation/)
- [GitHub Actions文档](https://docs.github.com/en/actions)
- [vcpkg文档](https://vcpkg.io/)
- [Conan文档](https://docs.conan.io/)
- [NSIS文档](https://nsis.sourceforge.io/Docs/)
