# HaLa Quantum Computing Module Makefile
# 简化的构建文件用于快速测试

CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11 -I. -I../include
LDFLAGS = -lm

# 源文件
CORE_SOURCES = core/qstate.c core/qgpu.c
GATE_SOURCES = gates/qgates.c
CIRCUIT_SOURCES = circuits/qcircuit.c
ALGORITHM_SOURCES = algorithms/qalgorithms.c
NOISE_SOURCES = noise/qnoise.c

ALL_SOURCES = $(CORE_SOURCES) $(GATE_SOURCES) $(CIRCUIT_SOURCES) $(ALGORITHM_SOURCES) $(NOISE_SOURCES)
OBJECTS = $(ALL_SOURCES:.c=.o)

# 目标
LIBRARY = libhala_quantum.a
EXAMPLE = examples/basic_examples

# 默认目标
all: $(LIBRARY) $(EXAMPLE)

# 构建静态库
$(LIBRARY): $(OBJECTS)
	ar rcs $@ $^
	@echo "量子计算库构建完成: $(LIBRARY)"

# 构建示例程序
$(EXAMPLE): examples/basic_examples.c $(LIBRARY)
	$(CC) $(CFLAGS) -o $@ $< $(LIBRARY) $(LDFLAGS)
	@echo "示例程序构建完成: $(EXAMPLE)"

# 编译规则
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 清理
clean:
	rm -f $(OBJECTS) $(LIBRARY) $(EXAMPLE)
	@echo "清理完成"

# 运行示例
run: $(EXAMPLE)
	./$(EXAMPLE)

# 调试构建
debug: CFLAGS += -g -DDEBUG
debug: clean all

# OpenMP支持
openmp: CFLAGS += -fopenmp
openmp: LDFLAGS += -fopenmp
openmp: all

# 帮助信息
help:
	@echo "HaLa量子计算模块构建系统"
	@echo ""
	@echo "可用目标:"
	@echo "  all      - 构建库和示例（默认）"
	@echo "  clean    - 清理构建文件"
	@echo "  run      - 运行示例程序"
	@echo "  debug    - 调试模式构建"
	@echo "  openmp   - 启用OpenMP并行"
	@echo "  help     - 显示此帮助信息"
	@echo ""
	@echo "示例:"
	@echo "  make              # 构建所有"
	@echo "  make clean        # 清理"
	@echo "  make run          # 构建并运行"
	@echo "  make openmp run   # OpenMP模式运行"

.PHONY: all clean run debug openmp help
