#!/bin/bash

# HaLa Documentation Build Script
# This script builds all documentation for the HaLa project

set -e  # Exit on error

echo "======================================"
echo "HaLa Documentation Build Script"
echo "======================================"
echo ""

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Function to print colored messages
print_info() {
    echo -e "${GREEN}[INFO]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# Check if we're in the docs directory
if [ ! -f "Doxyfile" ]; then
    print_error "Doxyfile not found. Please run this script from the docs directory."
    exit 1
fi

# Check for required tools
print_info "Checking for required tools..."

MISSING_TOOLS=0

if ! command -v doxygen &> /dev/null; then
    print_warning "Doxygen not found. API documentation will not be generated."
    MISSING_TOOLS=1
fi

if ! command -v sphinx-build &> /dev/null; then
    print_warning "Sphinx not found. HTML documentation will not be generated."
    print_info "Install with: pip install sphinx sphinx_rtd_theme"
    MISSING_TOOLS=1
fi

if [ $MISSING_TOOLS -eq 1 ]; then
    print_warning "Some tools are missing. Documentation build may be incomplete."
    read -p "Continue anyway? (y/n) " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        exit 1
    fi
fi

# Create output directories
print_info "Creating output directories..."
mkdir -p _build/html
mkdir -p api/html
mkdir -p api/xml

# Generate Doxygen documentation
if command -v doxygen &> /dev/null; then
    print_info "Generating API documentation with Doxygen..."
    doxygen Doxyfile
    print_info "Doxygen documentation generated successfully!"
else
    print_warning "Skipping Doxygen documentation generation."
fi

# Build Sphinx documentation
if command -v sphinx-build &> /dev/null; then
    print_info "Building HTML documentation with Sphinx..."
    sphinx-build -b html . _build/html
    print_info "Sphinx documentation built successfully!"
else
    print_warning "Skipping Sphinx documentation build."
fi

# Generate documentation statistics
print_info "Generating documentation statistics..."

DOC_FILES=$(find . -name "*.md" -o -name "*.rst" | wc -l)
EXAMPLE_FILES=$(find ../examples -name "*.py" -o -name "*.c" | wc -l)

echo ""
echo "======================================"
echo "Documentation Build Summary"
echo "======================================"
echo "Documentation files: $DOC_FILES"
echo "Example files: $EXAMPLE_FILES"
echo ""
echo "Output locations:"
echo "  - HTML docs: _build/html/index.html"
echo "  - API docs:  api/html/index.html"
echo ""

# Open documentation in browser (optional)
if [ "$1" == "--open" ]; then
    print_info "Opening documentation in browser..."
    if command -v xdg-open &> /dev/null; then
        xdg-open _build/html/index.html
    elif command -v open &> /dev/null; then
        open _build/html/index.html
    else
        print_warning "Could not open browser automatically."
    fi
fi

print_info "Documentation build complete!"
echo ""
echo "To view the documentation:"
echo "  1. Open _build/html/index.html in your browser"
echo "  2. Or run: make serve"
echo ""
