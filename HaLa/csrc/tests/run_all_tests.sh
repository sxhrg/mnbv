#!/bin/bash
# run_all_tests.sh - 运行所有测试的脚本

set -e

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo "=========================================="
echo "  HaLa Test Suite Runner"
echo "=========================================="
echo ""

# 测试目录
TEST_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${TEST_DIR}/build"

# 创建构建目录
mkdir -p "${BUILD_DIR}"

# 编译器设置
CXX=${CXX:-g++}
CXXFLAGS="-std=c++14 -Wall -Wextra -I${TEST_DIR} -I${TEST_DIR}/../include"
LDFLAGS="-pthread -lm"

# 测试文件列表
TESTS=(
    "test_numerical_computing"
    "test_linear_algebra"
    "test_sparse_matrix"
    "test_ode_solvers"
    "test_optimization"
    "test_statistics"
    "test_gis_module"
    "test_cfd_module"
    "test_electromagnetics"
    "test_graph_algorithms"
    "test_circuit_simulation"
    "test_integration"
    "test_performance_regression"
    "test_memory_leaks"
)

# 统计变量
TOTAL_TESTS=0
PASSED_TESTS=0
FAILED_TESTS=0
COMPILE_ERRORS=0

# 编译和运行测试
echo "Compiling and running tests..."
echo ""

for test in "${TESTS[@]}"; do
    echo -e "${YELLOW}[BUILD]${NC} ${test}"

    # 编译测试
    if ${CXX} ${CXXFLAGS} "${TEST_DIR}/${test}.cpp" -o "${BUILD_DIR}/${test}" ${LDFLAGS} 2>&1 | grep -v "warning:"; then
        echo -e "${GREEN}[COMPILED]${NC} ${test}"

        # 运行测试
        echo -e "${YELLOW}[RUN]${NC} ${test}"
        if "${BUILD_DIR}/${test}"; then
            echo -e "${GREEN}[PASSED]${NC} ${test}"
            ((PASSED_TESTS++))
        else
            echo -e "${RED}[FAILED]${NC} ${test}"
            ((FAILED_TESTS++))
        fi
    else
        echo -e "${RED}[COMPILE ERROR]${NC} ${test}"
        ((COMPILE_ERRORS++))
    fi

    ((TOTAL_TESTS++))
    echo ""
done

# 运行基准测试
echo "=========================================="
echo "  Running Benchmarks"
echo "=========================================="
echo ""

BENCHMARK_TESTS=(
    "test_integration"
    "test_performance_regression"
)

for test in "${BENCHMARK_TESTS[@]}"; do
    if [ -f "${BUILD_DIR}/${test}" ]; then
        echo -e "${YELLOW}[BENCHMARK]${NC} ${test}"
        "${BUILD_DIR}/${test}" --benchmark || true
        echo ""
    fi
done

# 内存泄漏检测（如果有valgrind）
if command -v valgrind &> /dev/null; then
    echo "=========================================="
    echo "  Memory Leak Detection (Valgrind)"
    echo "=========================================="
    echo ""

    if [ -f "${BUILD_DIR}/test_memory_leaks" ]; then
        valgrind --leak-check=full --show-leak-kinds=all \
                 --track-origins=yes --verbose \
                 "${BUILD_DIR}/test_memory_leaks" 2>&1 | \
                 grep -E "(definitely lost|indirectly lost|possibly lost|ERROR SUMMARY)"
    fi
    echo ""
fi

# 生成测试报告
echo "=========================================="
echo "  Test Summary"
echo "=========================================="
echo "Total Tests:      ${TOTAL_TESTS}"
echo -e "Passed:           ${GREEN}${PASSED_TESTS}${NC}"
echo -e "Failed:           ${RED}${FAILED_TESTS}${NC}"
echo -e "Compile Errors:   ${RED}${COMPILE_ERRORS}${NC}"
echo "=========================================="
echo ""

# 生成覆盖率报告（如果使用gcov）
if [ "${COVERAGE}" = "1" ]; then
    echo "Generating coverage report..."
    gcov "${BUILD_DIR}"/*.gcda 2>/dev/null || true
    echo ""
fi

# 清理选项
if [ "${CLEAN}" = "1" ]; then
    echo "Cleaning build directory..."
    rm -rf "${BUILD_DIR}"
    echo "Done."
fi

# 返回状态
if [ ${FAILED_TESTS} -eq 0 ] && [ ${COMPILE_ERRORS} -eq 0 ]; then
    echo -e "${GREEN}All tests passed!${NC}"
    exit 0
else
    echo -e "${RED}Some tests failed!${NC}"
    exit 1
fi
