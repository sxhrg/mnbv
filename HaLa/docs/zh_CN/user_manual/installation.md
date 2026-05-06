# 安装指南

本指南介绍在不同平台上安装HaLa的所有方法。

## 快速安装

对于大多数用户，最简单的安装方式是使用pip：

```bash
pip install hala
```

## 系统要求

### 最低要求
- **Python**: 3.8或更高版本
- **内存**: 4 GB
- **磁盘空间**: 500 MB
- **操作系统**: Windows 10+, Linux (内核 3.10+), macOS 10.14+

### 推荐配置
- **Python**: 3.10或更高版本
- **内存**: 8 GB或更多
- **磁盘空间**: 2 GB
- **CPU**: 支持AVX2的多核处理器
- **GPU** (可选): 支持CUDA的GPU用于加速

## 安装方法

### 1. 使用pip安装（推荐）

#### 稳定版本

```bash
pip install hala
```

#### 最新开发版本

```bash
pip install git+https://github.com/yourusername/hala.git
```

#### 安装可选依赖

```bash
# 安装所有可选功能
pip install hala[all]

# 安装特定功能
pip install hala[gpu]        # GPU加速
pip install hala[viz]        # 可视化工具
pip install hala[ml]         # 机器学习扩展
pip install hala[dev]        # 开发工具
```

### 2. 使用Conda安装

```bash
# 创建新环境
conda create -n hala python=3.10
conda activate hala

# 安装HaLa
conda install -c conda-forge hala
```

### 3. 从源码安装

#### 前置要求

**Linux/macOS:**
```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install build-essential cmake git python3-dev

# macOS (使用Homebrew)
brew install cmake gcc python3
```

**Windows:**
- 安装[Visual Studio 2019或更高版本](https://visualstudio.microsoft.com/)（包含C++工具）
- 安装[CMake](https://cmake.org/download/)
- 安装[Git](https://git-scm.com/download/win)

#### 构建和安装

```bash
# 克隆仓库
git clone https://github.com/yourusername/hala.git
cd hala

# 开发模式安装
pip install -e ".[dev]"
```

#### 构建选项

```bash
# 使用特定后端构建
export HALA_BUILD_RUST=ON
export HALA_BUILD_ZIG=OFF
pip install -e .

# 启用GPU支持
export HALA_ENABLE_CUDA=ON
pip install -e .

# 优化构建
export HALA_OPTIMIZE=ON
pip install -e .
```

### 4. Docker安装

```bash
# 拉取官方镜像
docker pull hala/hala:latest

# 在容器中运行HaLa
docker run -it hala/hala:latest python

# GPU支持
docker run --gpus all -it hala/hala:gpu python
```

## 平台特定说明

### Windows

#### 使用Windows子系统Linux (WSL)

在Windows上，我们推荐使用WSL2以获得最佳体验：

```bash
# 在WSL2终端中
sudo apt-get update
sudo apt-get install python3-pip
pip3 install hala
```

#### 原生Windows安装

```bash
# 使用PowerShell或命令提示符
pip install hala
```

**注意**: 某些功能可能需要Visual C++可再发行组件包。从[Microsoft](https://support.microsoft.com/zh-cn/help/2977003/the-latest-supported-visual-c-downloads)下载。

### Linux

#### Ubuntu/Debian

```bash
sudo apt-get update
sudo apt-get install python3-pip python3-dev
pip3 install hala
```

#### Fedora/RHEL/CentOS

```bash
sudo dnf install python3-pip python3-devel
pip3 install hala
```

#### Arch Linux

```bash
sudo pacman -S python-pip
pip install hala
```

### macOS

#### 使用Homebrew

```bash
brew install python3
pip3 install hala
```

#### 使用MacPorts

```bash
sudo port install python310
pip3 install hala
```

## GPU加速设置

### NVIDIA CUDA

1. 安装[CUDA Toolkit](https://developer.nvidia.com/cuda-downloads) (11.0或更高版本)
2. 安装cuDNN（可选但推荐）
3. 安装支持GPU的HaLa：

```bash
pip install hala[gpu]
```

4. 验证GPU支持：

```python
import hala as hl
print(hl.cuda.is_available())
print(hl.cuda.device_count())
```

### AMD ROCm

```bash
# 安装ROCm（仅Linux）
# 按照 https://rocmdocs.amd.com/ 的说明操作

# 安装支持ROCm的HaLa
pip install hala[rocm]
```

### Apple Metal (macOS)

在macOS 12.3+和Apple Silicon上自动启用Metal加速：

```python
import hala as hl
print(hl.metal.is_available())
```

## 验证安装

安装后，验证HaLa是否正常工作：

```python
import hala as hl

# 检查版本
print(f"HaLa版本: {hl.__version__}")

# 运行简单测试
x = hl.array([1, 2, 3, 4, 5])
y = hl.array([2, 4, 6, 8, 10])
z = x + y
print(f"测试结果: {z}")

# 检查可用后端
print(f"可用后端: {hl.backends.list_available()}")

# 运行内置测试
hl.test()
```

## 故障排查

### 导入错误

**问题**: `ImportError: No module named 'hala'`

**解决方案**:
```bash
# 确保pip使用正确的Python版本
python -m pip install hala

# 或明确指定Python版本
python3.10 -m pip install hala
```

### 构建错误

**问题**: 从源码安装时编译失败

**解决方案**:
```bash
# 安装构建依赖
pip install --upgrade pip setuptools wheel

# 使用详细输出构建
pip install -e . -v

# 检查CMake版本（应为3.15+）
cmake --version
```

### 缺少依赖

**问题**: `ImportError: libhala_core.so: cannot open shared object file`

**解决方案**:
```bash
# Linux: 更新库缓存
sudo ldconfig

# macOS: 设置库路径
export DYLD_LIBRARY_PATH=/path/to/hala/lib:$DYLD_LIBRARY_PATH

# Windows: 添加到PATH
set PATH=%PATH%;C:\path\to\hala\bin
```

### GPU未检测到

**问题**: GPU未被HaLa识别

**解决方案**:
```bash
# 检查CUDA安装
nvidia-smi

# 验证CUDA环境变量
echo $CUDA_HOME
echo $LD_LIBRARY_PATH

# 重新安装GPU支持
pip uninstall hala
pip install hala[gpu] --no-cache-dir
```

## 更新HaLa

### 更新到最新版本

```bash
pip install --upgrade hala
```

### 更新到特定版本

```bash
pip install hala==1.2.3
```

### 更新开发安装

```bash
cd /path/to/hala
git pull
pip install -e . --force-reinstall
```

## 卸载

```bash
pip uninstall hala
```

删除所有配置文件：

```bash
# Linux/macOS
rm -rf ~/.hala

# Windows
rmdir /s %USERPROFILE%\.hala
```

## 下一步

- [快速入门教程](quickstart.md) - 5分钟快速上手
- [核心概念](core_concepts.md) - 理解HaLa基础
- [API参考](../api/) - 探索完整API

## 获取帮助

- **文档**: https://hala.readthedocs.io/zh_CN/
- **GitHub Issues**: https://github.com/yourusername/hala/issues
- **中文论坛**: https://discuss.hala.dev/zh
- **QQ群**: 123456789
