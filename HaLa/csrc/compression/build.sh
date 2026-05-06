#!/bin/bash

# HaLa Model Compression Module Build Script

set -e

echo "=================================="
echo "Building HaLa Compression Module"
echo "=================================="

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Get script directory
SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
BUILD_DIR="${SCRIPT_DIR}/build"

# Parse arguments
BUILD_TYPE="Release"
CLEAN_BUILD=false
RUN_TESTS=false

while [[ $# -gt 0 ]]; do
    case $1 in
        --debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        --clean)
            CLEAN_BUILD=true
            shift
            ;;
        --test)
            RUN_TESTS=true
            shift
            ;;
        --help)
            echo "Usage: $0 [OPTIONS]"
            echo ""
            echo "Options:"
            echo "  --debug     Build in Debug mode (default: Release)"
            echo "  --clean     Clean build directory before building"
            echo "  --test      Run tests after building"
            echo "  --help      Show this help message"
            exit 0
            ;;
        *)
            echo -e "${RED}Unknown option: $1${NC}"
            exit 1
            ;;
    esac
done

# Clean build directory if requested
if [ "$CLEAN_BUILD" = true ]; then
    echo -e "${YELLOW}Cleaning build directory...${NC}"
    rm -rf "${BUILD_DIR}"
fi

# Create build directory
mkdir -p "${BUILD_DIR}"
cd "${BUILD_DIR}"

# Configure
echo -e "${GREEN}Configuring CMake...${NC}"
cmake .. -DCMAKE_BUILD_TYPE=${BUILD_TYPE}

# Build
echo -e "${GREEN}Building...${NC}"
cmake --build . --config ${BUILD_TYPE}

# Run tests if requested
if [ "$RUN_TESTS" = true ]; then
    echo -e "${GREEN}Running tests...${NC}"
    if [ -f "./test_compression" ]; then
        ./test_compression
    elif [ -f "./${BUILD_TYPE}/test_compression.exe" ]; then
        ./${BUILD_TYPE}/test_compression.exe
    else
        echo -e "${RED}Test executable not found${NC}"
        exit 1
    fi
fi

echo -e "${GREEN}Build completed successfully!${NC}"
echo ""
echo "Executable location: ${BUILD_DIR}/test_compression"
echo ""
echo "To run tests:"
echo "  cd ${BUILD_DIR}"
echo "  ./test_compression"
