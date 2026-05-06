#!/usr/bin/env python3
"""
基准测试系统验证脚本
验证所有模块是否正确安装和可用
"""
import sys
from pathlib import Path

# 添加项目路径
sys.path.insert(0, str(Path(__file__).parent.parent))

def check_dependencies():
    """检查依赖是否安装"""
    print("Checking dependencies...")

    required = {
        'numpy': 'NumPy',
        'scipy': 'SciPy',
        'psutil': 'psutil',
    }

    optional = {
        'torch': 'PyTorch (for CUDA benchmarks)',
        'matlab.engine': 'MATLAB Engine (for MATLAB comparison)',
    }

    missing_required = []
    missing_optional = []

    # 检查必需依赖
    for module, name in required.items():
        try:
            __import__(module)
            print(f"  ✓ {name}")
        except ImportError:
            print(f"  ✗ {name} - MISSING")
            missing_required.append(name)

    # 检查可选依赖
    for module, name in optional.items():
        try:
            __import__(module)
            print(f"  ✓ {name}")
        except ImportError:
            print(f"  ○ {name} - optional, not installed")
            missing_optional.append(name)

    if missing_required:
        print(f"\nERROR: Missing required dependencies: {', '.join(missing_required)}")
        print("Install with: pip install -r requirements.txt")
        return False

    print("\nAll required dependencies installed!")
    return True


def check_modules():
    """检查基准测试模块是否可导入"""
    print("\nChecking benchmark modules...")

    modules = [
        ('benchmarks.utils.benchmark_runner', 'BenchmarkRunner'),
        ('benchmarks.utils.timer', 'Timer'),
        ('benchmarks.utils.system_info', 'get_system_info'),
        ('benchmarks.utils.report_generator', 'ReportGenerator'),
        ('benchmarks.core.blas_benchmark', 'BLASBenchmark'),
        ('benchmarks.core.linalg_benchmark', 'LinalgBenchmark'),
        ('benchmarks.core.sparse_benchmark', 'SparseBenchmark'),
        ('benchmarks.core.fft_benchmark', 'FFTBenchmark'),
        ('benchmarks.core.optim_benchmark', 'OptimBenchmark'),
        ('benchmarks.engineering.cfd_benchmark', 'CFDBenchmark'),
        ('benchmarks.engineering.em_benchmark', 'EMBenchmark'),
        ('benchmarks.engineering.fem_benchmark', 'FEMBenchmark'),
        ('benchmarks.parallel.openmp_benchmark', 'OpenMPBenchmark'),
        ('benchmarks.parallel.cuda_benchmark', 'CUDABenchmark'),
        ('benchmarks.parallel.distributed_benchmark', 'DistributedBenchmark'),
        ('benchmarks.comparison.numpy_comparison', 'NumPyComparison'),
        ('benchmarks.comparison.scipy_comparison', 'SciPyComparison'),
        ('benchmarks.comparison.matlab_comparison', 'MATLABComparison'),
    ]

    failed = []
    for module_name, class_name in modules:
        try:
            module = __import__(module_name, fromlist=[class_name])
            getattr(module, class_name)
            print(f"  ✓ {module_name}.{class_name}")
        except Exception as e:
            print(f"  ✗ {module_name}.{class_name} - {e}")
            failed.append(f"{module_name}.{class_name}")

    if failed:
        print(f"\nERROR: Failed to import: {', '.join(failed)}")
        return False

    print("\nAll modules imported successfully!")
    return True


def run_simple_test():
    """运行简单的测试"""
    print("\nRunning simple test...")

    try:
        from benchmarks.utils.benchmark_runner import BenchmarkRunner
        import numpy as np

        runner = BenchmarkRunner(output_dir='test_results')

        def test_func(n):
            A = np.random.randn(n, n)
            B = np.random.randn(n, n)
            return np.dot(A, B)

        result = runner.run_benchmark(
            name='TestMatMul',
            func=test_func,
            args=[100],
            warmup=1,
            repeat=3,
            category='Test'
        )

        if result['status'] == 'success':
            print(f"  ✓ Test passed! Mean time: {result['stats']['mean']*1000:.2f}ms")
            return True
        else:
            print(f"  ✗ Test failed: {result['error']}")
            return False

    except Exception as e:
        print(f"  ✗ Test failed with exception: {e}")
        import traceback
        traceback.print_exc()
        return False


def check_system_info():
    """检查系统信息收集"""
    print("\nChecking system information collection...")

    try:
        from benchmarks.utils.system_info import get_system_info

        info = get_system_info()

        print(f"  Platform: {info['platform']['system']}")
        print(f"  CPU: {info['cpu'].get('model_name', 'Unknown')}")
        print(f"  CPU Cores: {info['cpu']['cores_physical']} physical, {info['cpu']['cores_logical']} logical")
        print(f"  Memory: {info['memory']['total_gb']:.1f} GB")

        if info['gpu']['available']:
            print(f"  GPU: {info['gpu']['backend']} - {len(info['gpu']['devices'])} device(s)")
        else:
            print(f"  GPU: Not available")

        print("  ✓ System information collected successfully!")
        return True

    except Exception as e:
        print(f"  ✗ Failed to collect system information: {e}")
        return False


def main():
    """主函数"""
    print("="*60)
    print("HaLa Benchmark Suite - Verification Script")
    print("="*60)

    results = []

    # 检查依赖
    results.append(("Dependencies", check_dependencies()))

    # 检查模块
    results.append(("Modules", check_modules()))

    # 检查系统信息
    results.append(("System Info", check_system_info()))

    # 运行简单测试
    results.append(("Simple Test", run_simple_test()))

    # 总结
    print("\n" + "="*60)
    print("Verification Summary")
    print("="*60)

    all_passed = True
    for name, passed in results:
        status = "✓ PASSED" if passed else "✗ FAILED"
        print(f"{name:20s}: {status}")
        if not passed:
            all_passed = False

    print("="*60)

    if all_passed:
        print("\n✓ All checks passed! The benchmark suite is ready to use.")
        print("\nNext steps:")
        print("  1. Run quick test: python quick_benchmark.py")
        print("  2. Run full suite: python run_benchmarks.py --all --html")
        print("  3. See QUICKSTART.md for more information")
        return 0
    else:
        print("\n✗ Some checks failed. Please fix the issues above.")
        return 1


if __name__ == '__main__':
    sys.exit(main())
