#!/bin/bash
# HaLa Linux构建脚本

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="${PROJECT_ROOT}/build"
INSTALL_DIR="${PROJECT_ROOT}/install"

# 默认配置
BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_TESTS="${BUILD_TESTS:-ON}"
BUILD_PYTHON="${BUILD_PYTHON:-ON}"
BUILD_RUST="${BUILD_RUST:-ON}"
BUILD_ZIG="${BUILD_ZIG:-OFF}"
PARALLEL_JOBS="${PARALLEL_JOBS:-$(nproc)}"

echo "=== HaLa Linux Build Script ==="
echo "Build Type: $BUILD_TYPE"
echo "Build Tests: $BUILD_TESTS"
echo "Build Python: $BUILD_PYTHON"
echo "Build Rust: $BUILD_RUST"
echo "Parallel Jobs: $PARALLEL_JOBS"
echo ""

# 检查依赖
check_dependencies() {
    echo "Checking dependencies..."

    if ! command -v cmake &> /dev/null; then
        echo "Error: cmake not found. Please install cmake."
        exit 1
    fi

    if ! command -v gcc &> /dev/null && ! command -v clang &> /dev/null; then
        echo "Error: No C compiler found. Please install gcc or clang."
        exit 1
    fi

    if [ "$BUILD_RUST" = "ON" ] && ! command -v cargo &> /dev/null; then
        echo "Warning: cargo not found. Rust modules will be disabled."
        BUILD_RUST="OFF"
    fi

    if [ "$BUILD_ZIG" = "ON" ] && ! command -v zig &> /dev/null; then
        echo "Warning: zig not found. Zig modules will be disabled."
        BUILD_ZIG="OFF"
    fi

    echo "Dependencies check passed."
    echo ""
}

# 配置构建
configure() {
    echo "Configuring build..."

    mkdir -p "$BUILD_DIR"

    cmake -S "$PROJECT_ROOT" -B "$BUILD_DIR" \
        -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
        -DCMAKE_INSTALL_PREFIX="$INSTALL_DIR" \
        -DHALA_BUILD_TESTS="$BUILD_TESTS" \
        -DHALA_BUILD_PYTHON="$BUILD_PYTHON" \
        -DHALA_BUILD_RUST="$BUILD_RUST" \
        -DHALA_BUILD_ZIG="$BUILD_ZIG" \
        -DHALA_BUILD_SHARED=ON \
        -DHALA_ENABLE_AVX2=ON \
        -G Ninja

    echo "Configuration complete."
    echo ""
}

# 编译
build() {
    echo "Building..."

    cmake --build "$BUILD_DIR" \
        --config "$BUILD_TYPE" \
        --parallel "$PARALLEL_JOBS"

    echo "Build complete."
    echo ""
}

# 运行测试
run_tests() {
    if [ "$BUILD_TESTS" = "ON" ]; then
        echo "Running tests..."

        ctest --test-dir "$BUILD_DIR" \
            --build-config "$BUILD_TYPE" \
            --output-on-failure \
            --parallel "$PARALLEL_JOBS"

        echo "Tests complete."
        echo ""
    fi
}

# 安装
install() {
    echo "Installing..."

    cmake --install "$BUILD_DIR" \
        --config "$BUILD_TYPE"

    echo "Installation complete."
    echo ""
}

# 打包
package() {
    echo "Creating package..."

    cd "$INSTALL_DIR"
    tar czf "${PROJECT_ROOT}/hala-linux-x64.tar.gz" *

    echo "Package created: hala-linux-x64.tar.gz"
    echo ""
}

# 清理
clean() {
    echo "Cleaning build artifacts..."

    rm -rf "$BUILD_DIR"
    rm -rf "$INSTALL_DIR"

    echo "Clean complete."
    echo ""
}

# 主流程
main() {
    case "${1:-all}" in
        check)
            check_dependencies
            ;;
        configure)
            check_dependencies
            configure
            ;;
        build)
            build
            ;;
        test)
            run_tests
            ;;
        install)
            install
            ;;
        package)
            package
            ;;
        clean)
            clean
            ;;
        all)
            check_dependencies
            configure
            build
            run_tests
            install
            ;;
        *)
            echo "Usage: $0 {check|configure|build|test|install|package|clean|all}"
            exit 1
            ;;
    esac
}

main "$@"
