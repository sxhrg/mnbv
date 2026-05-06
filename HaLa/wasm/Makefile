# HaLa WebAssembly Makefile

EMCC = emcc
EMXX = em++

# 编译标志
CFLAGS = -I../csrc/include -I../csrc/core -I../csrc/numeric -I../csrc/linalg -I../csrc/stats -I../csrc/signal -I../csrc/image
CXXFLAGS = $(CFLAGS) -std=c++17
WASM_FLAGS = -s WASM=1 -s ALLOW_MEMORY_GROWTH=1 -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap","getValue","setValue"]'
SIMD_FLAGS = -msimd128 -s SIMD=1
WORKER_FLAGS = -s USE_PTHREADS=1 -s PTHREAD_POOL_SIZE=4

# 优化标志
DEBUG_FLAGS = -O0 -g -s ASSERTIONS=1 -s SAFE_HEAP=1
RELEASE_FLAGS = -O3 -s ASSERTIONS=0 --closure 1
SIZE_OPT_FLAGS = -Os -s ASSERTIONS=0 --closure 1

# 导出函数
EXPORTED_FUNCTIONS = -s EXPORTED_FUNCTIONS='[\
	"_malloc",\
	"_free",\
	"_hala_dense_vector_sum",\
	"_hala_dense_vector_asum",\
	"_hala_dense_vector_nrm2",\
	"_hala_dense_vector_dot",\
	"_hala_dense_vector_copy",\
	"_hala_dense_vector_fill",\
	"_hala_dense_vector_scal",\
	"_hala_dense_vector_axpy",\
	"_hala_dense_vector_vadd",\
	"_hala_dense_vector_vmul",\
	"_hala_matrix_multiply",\
	"_hala_matrix_transpose",\
	"_hala_matrix_inverse",\
	"_hala_stats_mean",\
	"_hala_stats_variance",\
	"_hala_stats_correlation",\
	"_hala_fft_forward",\
	"_hala_fft_inverse",\
	"_hala_image_convolve",\
	"_hala_image_gaussian_blur"\
]'

# 源文件
CORE_SRCS = src/core/numeric_core.c src/core/linalg_core.c src/core/memory.c
STATS_SRCS = src/stats/descriptive.c src/stats/distributions.c
SIGNAL_SRCS = src/signal/fft.c src/signal/filter.c
IMAGE_SRCS = src/image/filter.c src/image/transform.c
BINDINGS_SRCS = src/bindings/js_bindings.cpp

ALL_SRCS = $(CORE_SRCS) $(STATS_SRCS) $(SIGNAL_SRCS) $(IMAGE_SRCS) $(BINDINGS_SRCS)

# 输出目录
DIST_DIR = dist
BUILD_DIR = build

# 目标
.PHONY: all clean debug release size-opt numeric linalg stats signal image examples test

all: release

# 发布版本（平衡性能和大小）
release: $(DIST_DIR)/hala.js $(DIST_DIR)/hala.wasm

$(DIST_DIR)/hala.js: $(ALL_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMXX) $(CXXFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) $(EXPORTED_FUNCTIONS) \
		-o $@ $(ALL_SRCS) \
		--pre-js src/bindings/pre.js \
		--post-js src/bindings/post.js

# 调试版本
debug: $(DIST_DIR)/hala-debug.js

$(DIST_DIR)/hala-debug.js: $(ALL_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMXX) $(CXXFLAGS) $(WASM_FLAGS) $(DEBUG_FLAGS) $(EXPORTED_FUNCTIONS) \
		-o $@ $(ALL_SRCS) \
		--pre-js src/bindings/pre.js \
		--post-js src/bindings/post.js

# 大小优化版本
size-opt: $(DIST_DIR)/hala-min.js

$(DIST_DIR)/hala-min.js: $(ALL_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMXX) $(CXXFLAGS) $(WASM_FLAGS) $(SIZE_OPT_FLAGS) $(EXPORTED_FUNCTIONS) \
		-o $@ $(ALL_SRCS) \
		--pre-js src/bindings/pre.js \
		--post-js src/bindings/post.js

# SIMD版本
simd: $(DIST_DIR)/hala-simd.js

$(DIST_DIR)/hala-simd.js: $(ALL_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMXX) $(CXXFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) $(SIMD_FLAGS) $(EXPORTED_FUNCTIONS) \
		-o $@ $(ALL_SRCS) \
		--pre-js src/bindings/pre.js \
		--post-js src/bindings/post.js

# Worker版本（多线程）
worker: $(DIST_DIR)/hala-worker.js

$(DIST_DIR)/hala-worker.js: $(ALL_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMXX) $(CXXFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) $(WORKER_FLAGS) $(EXPORTED_FUNCTIONS) \
		-o $@ $(ALL_SRCS) \
		--pre-js src/bindings/pre.js \
		--post-js src/bindings/post.js

# 单独模块
numeric: $(DIST_DIR)/hala-numeric.js

$(DIST_DIR)/hala-numeric.js: $(CORE_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMCC) $(CFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) \
		-o $@ $(CORE_SRCS)

linalg: $(DIST_DIR)/hala-linalg.js

$(DIST_DIR)/hala-linalg.js: src/core/linalg_core.c
	@mkdir -p $(DIST_DIR)
	$(EMCC) $(CFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) \
		-o $@ $<

stats: $(DIST_DIR)/hala-stats.js

$(DIST_DIR)/hala-stats.js: $(STATS_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMCC) $(CFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) \
		-o $@ $(STATS_SRCS)

signal: $(DIST_DIR)/hala-signal.js

$(DIST_DIR)/hala-signal.js: $(SIGNAL_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMCC) $(CFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) \
		-o $@ $(SIGNAL_SRCS)

image: $(DIST_DIR)/hala-image.js

$(DIST_DIR)/hala-image.js: $(IMAGE_SRCS)
	@mkdir -p $(DIST_DIR)
	$(EMCC) $(CFLAGS) $(WASM_FLAGS) $(RELEASE_FLAGS) \
		-o $@ $(IMAGE_SRCS)

# 示例
examples: all
	@mkdir -p examples/calculator/dist
	@mkdir -p examples/visualization/dist
	@mkdir -p examples/tutorial/dist
	cp $(DIST_DIR)/hala.js examples/calculator/dist/
	cp $(DIST_DIR)/hala.wasm examples/calculator/dist/
	cp $(DIST_DIR)/hala.js examples/visualization/dist/
	cp $(DIST_DIR)/hala.wasm examples/visualization/dist/
	cp $(DIST_DIR)/hala.js examples/tutorial/dist/
	cp $(DIST_DIR)/hala.wasm examples/tutorial/dist/

# 测试
test: debug
	node tests/test_numeric.js
	node tests/test_linalg.js
	node tests/test_stats.js

# 清理
clean:
	rm -rf $(DIST_DIR) $(BUILD_DIR)
	rm -rf examples/*/dist

# 帮助
help:
	@echo "HaLa WebAssembly Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all        - Build release version (default)"
	@echo "  release    - Build optimized release version"
	@echo "  debug      - Build debug version with assertions"
	@echo "  size-opt   - Build size-optimized version"
	@echo "  simd       - Build SIMD-enabled version"
	@echo "  worker     - Build multi-threaded version"
	@echo "  numeric    - Build numeric module only"
	@echo "  linalg     - Build linear algebra module only"
	@echo "  stats      - Build statistics module only"
	@echo "  signal     - Build signal processing module only"
	@echo "  image      - Build image processing module only"
	@echo "  examples   - Build and copy to examples"
	@echo "  test       - Run tests"
	@echo "  clean      - Remove build artifacts"
	@echo "  help       - Show this help message"
