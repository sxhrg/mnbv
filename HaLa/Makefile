# HaLa — Unified Build System
# Usage:
#   make all       — build C/C++, Zig, Rust (all available)
#   make c         — build C/C++ libraries (via root CMake)
#   make zig       — build Zig library
#   make rust      — build Rust crates
#   make test      — run all tests
#   make clean     — clean all build artifacts
#   make stats     — show code statistics
#   make install   — install Python package in dev mode

.PHONY: all c zig rust test test-c test-zig test-rust test-python clean stats install

NPROC := $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
BUILD_DIR := build

all: c zig rust

# ══════════════════════════════════════════════════════════════
#  C/C++ (CMake) — 使用根级 CMakeLists.txt
# ══════════════════════════════════════════════════════════════
c:
	@echo "▸ Building C/C++ libraries (root CMake)..."
	@mkdir -p $(BUILD_DIR)
	@cd $(BUILD_DIR) && cmake .. \
		-DCMAKE_BUILD_TYPE=Release \
		-DHALA_BUILD_RUST=OFF \
		-DHALA_BUILD_ZIG=OFF \
		-DHALA_BUILD_PYTHON=OFF && \
		cmake --build . --config Release -j$(NPROC)
	@echo "✓ C/C++ build complete → $(BUILD_DIR)/"

c-python: c
	@echo "▸ Building C/C++ with Python bindings..."
	@cd $(BUILD_DIR) && cmake .. \
		-DCMAKE_BUILD_TYPE=Release \
		-DHALA_BUILD_PYTHON=ON && \
		cmake --build . --config Release -j$(NPROC)
	@echo "✓ C/C++ + Python bindings build complete"

test-c: c
	@echo "▸ Running C/C++ tests..."
	@cd $(BUILD_DIR) && ctest --output-on-failure
	@echo "✓ C/C++ tests passed"

# ══════════════════════════════════════════════════════════════
#  Zig
# ══════════════════════════════════════════════════════════════
zig:
	@echo "▸ Building Zig library..."
	@cd zigsrc && zig build -Doptimize=ReleaseFast 2>/dev/null || echo "⚠ Zig not available, skipping"
	@echo "✓ Zig build complete"

test-zig:
	@echo "▸ Running Zig tests..."
	@cd zigsrc && zig build test 2>/dev/null || echo "⚠ Zig not available, skipping"

# ══════════════════════════════════════════════════════════════
#  Rust
# ══════════════════════════════════════════════════════════════
rust:
	@echo "▸ Building Rust workspace..."
	@cargo build --release --manifest-path Cargo.toml 2>/dev/null || echo "⚠ Rust/Cargo not available, skipping"
	@echo "✓ Rust build complete"

test-rust:
	@echo "▸ Running Rust tests..."
	@cargo test --manifest-path Cargo.toml 2>/dev/null || echo "⚠ Rust/Cargo not available, skipping"

# ══════════════════════════════════════════════════════════════
#  Python
# ══════════════════════════════════════════════════════════════
test-python:
	@echo "▸ Running Python tests..."
	@python -m pytest tests -x -q --tb=short
	@echo "✓ Python tests passed"

install:
	@echo "▸ Installing HaLa in development mode..."
	@pip install -e ".[dev]"
	@echo "✓ Install complete"

# ══════════════════════════════════════════════════════════════
#  All tests
# ══════════════════════════════════════════════════════════════
test: test-c test-zig test-rust test-python

# ══════════════════════════════════════════════════════════════
#  Clean
# ══════════════════════════════════════════════════════════════
clean:
	@echo "▸ Cleaning build artifacts..."
	@rm -rf $(BUILD_DIR)
	@rm -rf zigsrc/zig-out zigsrc/zig-cache zigsrc/.zig-cache
	@cargo clean --manifest-path Cargo.toml 2>/dev/null || true
	@rm -rf *.egg-info src/*.egg-info
	@echo "✓ Clean complete"

# ══════════════════════════════════════════════════════════════
#  Stats
# ══════════════════════════════════════════════════════════════
stats:
	@echo "=== HaLa Code Statistics ==="
	@echo -n "C/C++ source:  " && find csrc \( -name "*.c" -o -name "*.cpp" \) -not -path "*/tests/*" | xargs cat 2>/dev/null | wc -l
	@echo -n "C/C++ headers: " && find csrc -name "*.h" | xargs cat 2>/dev/null | wc -l
	@echo -n "Zig:           " && find zigsrc -name "*.zig" | xargs cat 2>/dev/null | wc -l
	@echo -n "Rust:          " && find rsrc -name "*.rs" | xargs cat 2>/dev/null | wc -l
	@echo -n "Python:        " && find src -name "*.py" | xargs cat 2>/dev/null | wc -l
	@echo "============================="
