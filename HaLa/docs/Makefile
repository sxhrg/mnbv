# Makefile for HaLa Documentation

# Sphinx configuration
SPHINXOPTS    =
SPHINXBUILD   = sphinx-build
SOURCEDIR     = .
BUILDDIR      = _build

# Doxygen configuration
DOXYFILE      = Doxyfile

# Help target
.PHONY: help
help:
	@echo "HaLa Documentation Build System"
	@echo ""
	@echo "Available targets:"
	@echo "  html        - Build HTML documentation with Sphinx"
	@echo "  doxygen     - Generate API documentation with Doxygen"
	@echo "  all         - Build both Sphinx and Doxygen documentation"
	@echo "  clean       - Remove build artifacts"
	@echo "  serve       - Start local documentation server"
	@echo "  pdf         - Build PDF documentation (requires LaTeX)"
	@echo ""

# Build HTML documentation
.PHONY: html
html:
	@echo "Building HTML documentation..."
	$(SPHINXBUILD) -b html $(SOURCEDIR) $(BUILDDIR)/html $(SPHINXOPTS)
	@echo ""
	@echo "Build finished. HTML pages are in $(BUILDDIR)/html"

# Generate Doxygen documentation
.PHONY: doxygen
doxygen:
	@echo "Generating Doxygen documentation..."
	@if command -v doxygen >/dev/null 2>&1; then \
		doxygen $(DOXYFILE); \
		echo "Doxygen documentation generated in api/"; \
	else \
		echo "Error: Doxygen not found. Please install Doxygen."; \
		exit 1; \
	fi

# Build all documentation
.PHONY: all
all: doxygen html
	@echo ""
	@echo "All documentation built successfully!"

# Clean build artifacts
.PHONY: clean
clean:
	@echo "Cleaning build artifacts..."
	rm -rf $(BUILDDIR)
	rm -rf api/html api/xml
	rm -rf _static _templates
	find . -name "*.pyc" -delete
	find . -name "__pycache__" -delete
	@echo "Clean complete."

# Start local documentation server
.PHONY: serve
serve: html
	@echo "Starting documentation server at http://localhost:8000"
	@cd $(BUILDDIR)/html && python -m http.server 8000

# Build PDF documentation
.PHONY: pdf
pdf:
	@echo "Building PDF documentation..."
	$(SPHINXBUILD) -b latex $(SOURCEDIR) $(BUILDDIR)/latex $(SPHINXOPTS)
	@cd $(BUILDDIR)/latex && make
	@echo ""
	@echo "PDF documentation is in $(BUILDDIR)/latex/HaLa.pdf"

# Check documentation for issues
.PHONY: check
check:
	@echo "Checking documentation..."
	$(SPHINXBUILD) -b linkcheck $(SOURCEDIR) $(BUILDDIR)/linkcheck $(SPHINXOPTS)
	@echo ""
	@echo "Link check complete. Results in $(BUILDDIR)/linkcheck"

# Build documentation in different languages
.PHONY: html-en
html-en:
	@echo "Building English documentation..."
	$(SPHINXBUILD) -b html -D language=en $(SOURCEDIR)/en_US $(BUILDDIR)/html/en $(SPHINXOPTS)

.PHONY: html-zh
html-zh:
	@echo "Building Chinese documentation..."
	$(SPHINXBUILD) -b html -D language=zh_CN $(SOURCEDIR)/zh_CN $(BUILDDIR)/html/zh $(SPHINXOPTS)

# Install documentation dependencies
.PHONY: install-deps
install-deps:
	@echo "Installing documentation dependencies..."
	pip install -r requirements-docs.txt
	@echo "Dependencies installed."

# Watch for changes and rebuild
.PHONY: watch
watch:
	@echo "Watching for changes..."
	@if command -v sphinx-autobuild >/dev/null 2>&1; then \
		sphinx-autobuild $(SOURCEDIR) $(BUILDDIR)/html $(SPHINXOPTS); \
	else \
		echo "Error: sphinx-autobuild not found."; \
		echo "Install with: pip install sphinx-autobuild"; \
		exit 1; \
	fi
