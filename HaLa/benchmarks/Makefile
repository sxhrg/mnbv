# HaLa Benchmark Suite Makefile
# 提供便捷的命令来运行基准测试

.PHONY: help install verify quick all core engineering parallel comparison clean

help:
	@echo "HaLa Benchmark Suite - Available Commands"
	@echo "=========================================="
	@echo ""
	@echo "Setup:"
	@echo "  make install      - Install dependencies"
	@echo "  make verify       - Verify installation"
	@echo ""
	@echo "Run Benchmarks:"
	@echo "  make quick        - Run quick benchmark (2-3 min)"
	@echo "  make all          - Run all benchmarks with HTML report"
	@echo "  make core         - Run core performance benchmarks"
	@echo "  make engineering  - Run engineering simulation benchmarks"
	@echo "  make parallel     - Run parallel performance benchmarks"
	@echo "  make comparison   - Run comparison benchmarks"
	@echo ""
	@echo "Specific Tests:"
	@echo "  make blas         - Run BLAS benchmarks"
	@echo "  make linalg       - Run linear algebra benchmarks"
	@echo "  make sparse       - Run sparse matrix benchmarks"
	@echo "  make fft          - Run FFT benchmarks"
	@echo "  make optim        - Run optimization benchmarks"
	@echo ""
	@echo "Utilities:"
	@echo "  make clean        - Clean benchmark results"
	@echo "  make examples     - Run examples"
	@echo ""

install:
	@echo "Installing dependencies..."
	pip install -r requirements.txt

verify:
	@echo "Verifying installation..."
	python verify_installation.py

quick:
	@echo "Running quick benchmark..."
	python quick_benchmark.py

all:
	@echo "Running all benchmarks..."
	python run_benchmarks.py --all --html

core:
	@echo "Running core performance benchmarks..."
	python run_benchmarks.py --core --html

engineering:
	@echo "Running engineering simulation benchmarks..."
	python run_benchmarks.py --engineering --html

parallel:
	@echo "Running parallel performance benchmarks..."
	python run_benchmarks.py --parallel --html

comparison:
	@echo "Running comparison benchmarks..."
	python run_benchmarks.py --comparison --html

blas:
	@echo "Running BLAS benchmarks..."
	python run_benchmarks.py --blas --html

linalg:
	@echo "Running linear algebra benchmarks..."
	python run_benchmarks.py --linalg --html

sparse:
	@echo "Running sparse matrix benchmarks..."
	python run_benchmarks.py --sparse --html

fft:
	@echo "Running FFT benchmarks..."
	python run_benchmarks.py --fft --html

optim:
	@echo "Running optimization benchmarks..."
	python run_benchmarks.py --optim --html

cfd:
	@echo "Running CFD benchmarks..."
	python run_benchmarks.py --cfd --html

em:
	@echo "Running electromagnetic benchmarks..."
	python run_benchmarks.py --em --html

fem:
	@echo "Running FEM benchmarks..."
	python run_benchmarks.py --fem --html

openmp:
	@echo "Running OpenMP benchmarks..."
	python run_benchmarks.py --openmp --html

cuda:
	@echo "Running CUDA benchmarks..."
	python run_benchmarks.py --cuda --html

numpy:
	@echo "Running NumPy comparison..."
	python run_benchmarks.py --numpy --html

scipy:
	@echo "Running SciPy comparison..."
	python run_benchmarks.py --scipy --html

examples:
	@echo "Running examples..."
	python examples.py

clean:
	@echo "Cleaning benchmark results..."
	rm -rf benchmark_results/
	rm -rf my_benchmarks/
	rm -rf test_results/
	rm -rf __pycache__/
	find . -type d -name __pycache__ -exec rm -rf {} + 2>/dev/null || true
	find . -type f -name "*.pyc" -delete 2>/dev/null || true
	@echo "Clean complete!"
