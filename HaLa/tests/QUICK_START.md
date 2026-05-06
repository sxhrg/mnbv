# HaLa 测试套件 - 快速开始指南

## 快速开始

### 1. 安装依赖

```bash
pip install pytest pytest-cov pytest-xdist numpy scipy
```

### 2. 运行测试

#### 运行所有测试
```bash
cd /f/xunlie/xunlie/backstage-master/HaLa
python run_tests.py all
```

#### 运行特定类别
```bash
# 集成测试
python run_tests.py integration

# 端到端测试
python run_tests.py e2e

# 性能测试
python run_tests.py performance

# 快速测试（排除慢速测试）
python run_tests.py fast
```

#### 使用pytest直接运行
```bash
# 运行所有测试
pytest tests/

# 运行集成测试
pytest tests/integration/

# 运行端到端测试
pytest tests/e2e/

# 运行性能测试
pytest tests/performance/

# 运行特定文件
pytest tests/integration/test_01_numerical_linalg.py

# 运行特定测试
pytest tests/integration/test_01_numerical_linalg.py::TestNumericalLinearAlgebraIntegration::test_matrix_operations_with_numerical_functions
```

### 3. 生成覆盖率报告

```bash
# 运行测试并生成覆盖率报告
python run_tests.py all --coverage

# 查看HTML报告
# 打开 htmlcov/index.html
```

### 4. 并行运行测试

```bash
# 自动检测CPU核心数并并行运行
python run_tests.py all --parallel

# 或使用pytest直接运行
pytest tests/ -n auto
```

## 测试标记

使用pytest标记过滤测试：

```bash
# 运行集成测试
pytest -m integration

# 运行端到端测试
pytest -m e2e

# 运行性能测试
pytest -m performance

# 排除慢速测试
pytest -m "not slow"

# 组合标记
pytest -m "integration and not slow"
```

## 常用命令

### 详细输出
```bash
pytest tests/ -v
pytest tests/ -vv  # 更详细
```

### 失败时停止
```bash
pytest tests/ -x
```

### 显示最慢的测试
```bash
pytest tests/ --durations=10
```

### 只运行失败的测试
```bash
pytest tests/ --lf
```

### 运行上次失败的测试，然后运行其他测试
```bash
pytest tests/ --ff
```

### 关键字过滤
```bash
# 运行名称包含"matrix"的测试
pytest tests/ -k matrix

# 运行名称包含"optimization"的测试
pytest tests/ -k optimization
```

## 测试结构

```
tests/
├── integration/          # 集成测试 (20个)
│   ├── test_01_numerical_linalg.py
│   ├── test_02_sparse_solver.py
│   ├── test_03_ode_optimization.py
│   ├── test_04_cfd_visualization.py
│   ├── test_05_electromagnetic_fem.py
│   ├── test_06_ml_dataset.py
│   ├── test_07_distributed_training_model_zoo.py
│   ├── test_08_automl_experiment.py
│   ├── test_09_python_bindings_core.py
│   ├── test_10_wasm_visualization.py
│   └── test_11_20_additional_integrations.py
│
├── e2e/                  # 端到端测试 (15个)
│   ├── test_e2e_01_scientific_computing.py
│   ├── test_e2e_02_engineering_simulation.py
│   ├── test_e2e_03_07_ml_workflows.py
│   └── test_e2e_08_15_domain_workflows.py
│
├── performance/          # 性能测试 (5个)
│   └── test_performance_suite.py
│
└── utils/               # 测试工具
    ├── test_data_generator.py
    ├── mocks.py
    ├── fixtures.py
    └── assertions.py
```

## 编写新测试

### 集成测试模板

```python
import pytest
import numpy as np
import sys
import os

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))

try:
    import hala
except ImportError:
    pytest.skip("HaLa not available", allow_module_level=True)


class TestMyIntegration:
    """Test my module integration."""

    def test_feature_integration(self):
        """Test feature integration."""
        # Setup
        data = np.random.randn(100, 10)
        
        # Execute
        result = process_data(data)
        
        # Verify
        assert result is not None
        assert result.shape == (100, 5)
```

### 端到端测试模板

```python
class TestMyWorkflow:
    """Test complete workflow."""

    def test_complete_pipeline(self):
        """Test complete pipeline from start to finish."""
        # Step 1: Data preparation
        data = load_data()
        assert data is not None
        
        # Step 2: Processing
        processed = process(data)
        assert processed.shape[0] > 0
        
        # Step 3: Analysis
        results = analyze(processed)
        assert results['accuracy'] > 0.8
        
        # Step 4: Verification
        assert 'metrics' in results
```

## 使用测试工具

### 测试数据生成器

```python
from tests.utils import TestDataGenerator

# 创建生成器
gen = TestDataGenerator(seed=42)

# 生成矩阵
matrix = gen.generate_matrix((100, 100), matrix_type='symmetric')

# 生成时间序列
series = gen.generate_time_series(1000, series_type='sinusoidal')

# 生成ML数据集
X, y = gen.generate_ml_dataset(500, 20, task='classification')
```

### 使用断言辅助函数

```python
from tests.utils.assertions import (
    assert_array_close,
    assert_symmetric,
    assert_positive_definite,
    assert_convergence
)

# 检查数组接近
assert_array_close(result, expected, rtol=1e-7)

# 检查对称性
assert_symmetric(matrix)

# 检查正定性
assert_positive_definite(matrix)

# 检查收敛
assert_convergence(loss_history, threshold=1e-6)
```

## 调试测试

### 进入调试器
```bash
pytest tests/ --pdb  # 失败时进入pdb
pytest tests/ --pdbcls=IPython.terminal.debugger:Pdb  # 使用IPython调试器
```

### 打印输出
```bash
pytest tests/ -s  # 显示print输出
```

### 详细错误信息
```bash
pytest tests/ --tb=long  # 长格式traceback
pytest tests/ --tb=short  # 短格式traceback
```

## 持续集成

### GitHub Actions 示例

```yaml
name: Tests

on: [push, pull_request]

jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v2
      - name: Set up Python
        uses: actions/setup-python@v2
        with:
          python-version: 3.9
      - name: Install dependencies
        run: |
          pip install -r requirements.txt
          pip install pytest pytest-cov pytest-xdist
      - name: Run tests
        run: |
          python run_tests.py all --coverage --parallel
      - name: Upload coverage
        uses: codecov/codecov-action@v2
```

## 常见问题

### Q: 测试运行很慢怎么办？
A: 使用并行运行：`python run_tests.py all --parallel`

### Q: 如何只运行快速测试？
A: 使用：`python run_tests.py fast` 或 `pytest -m "not slow"`

### Q: 如何查看测试覆盖率？
A: 运行：`python run_tests.py all --coverage`，然后打开 `htmlcov/index.html`

### Q: 如何调试失败的测试？
A: 使用：`pytest tests/path/to/test.py --pdb`

### Q: 如何添加新的测试？
A: 参考测试模板，在相应目录下创建新的测试文件

## 更多信息

- 完整文档: `tests/TEST_SUITE_README.md`
- 测试清单: `tests/TEST_CHECKLIST.md`
- 实现报告: `tests/IMPLEMENTATION_REPORT.md`

## 获取帮助

```bash
# pytest帮助
pytest --help

# 查看可用标记
pytest --markers

# 查看可用fixtures
pytest --fixtures
```
