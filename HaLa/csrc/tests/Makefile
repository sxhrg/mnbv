# Makefile for HaLa Test Framework
# Compiles and runs all test suites

CXX = g++
CXXFLAGS = -std=c++14 -Wall -Wextra -O2 -I.
LDFLAGS = -pthread -lm

# Test executables
FRAMEWORK_TEST = test_framework
BENCHMARK_TEST = test_benchmark
STRESS_TEST = test_stress
REGRESSION_TEST = test_regression

# Core module tests
NUMERICAL_TEST = test_numerical_computing
LINALG_TEST = test_linear_algebra
SPARSE_TEST = test_sparse_matrix
ODE_TEST = test_ode_solvers
OPTIM_TEST = test_optimization
STATS_TEST = test_statistics

# Engineering simulation tests
GIS_TEST = test_gis_module
CFD_TEST = test_cfd_module
EM_TEST = test_electromagnetics
CIRCUIT_TEST = test_circuit_simulation

# Algorithm library tests
GRAPH_TEST = test_graph_algorithms

# Integration and performance tests
INTEGRATION_TEST = test_integration
PERF_REGRESSION_TEST = test_performance_regression
MEMORY_TEST = test_memory_leaks

# All test executables
CORE_TESTS = $(NUMERICAL_TEST) $(LINALG_TEST) $(SPARSE_TEST) $(ODE_TEST) $(OPTIM_TEST) $(STATS_TEST)
ENGINEERING_TESTS = $(GIS_TEST) $(CFD_TEST) $(EM_TEST) $(CIRCUIT_TEST)
ALGORITHM_TESTS = $(GRAPH_TEST)
SYSTEM_TESTS = $(INTEGRATION_TEST) $(PERF_REGRESSION_TEST) $(MEMORY_TEST)

ALL_TESTS = $(FRAMEWORK_TEST) $(BENCHMARK_TEST) $(STRESS_TEST) $(REGRESSION_TEST) \
            $(CORE_TESTS) $(ENGINEERING_TESTS) $(ALGORITHM_TESTS) $(SYSTEM_TESTS)

# Example test executables
EXAMPLE_TESTS = example_framework example_benchmark example_stress example_regression

# Output directory for test results
TEST_RESULTS_DIR = test_results

.PHONY: all examples clean run run-examples help

# Default target
all: $(ALL_TESTS)
	@echo "All tests compiled successfully!"

# Compile example tests
examples: $(EXAMPLE_TESTS)
	@echo "All example tests compiled successfully!"

# Framework test
$(FRAMEWORK_TEST): example_framework_test.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling framework test..."
	$(CXX) $(CXXFLAGS) example_framework_test.cpp -o $(FRAMEWORK_TEST)

# Benchmark test
$(BENCHMARK_TEST): example_benchmark_test.cpp hala_benchmark.hpp
	@echo "Compiling benchmark test..."
	$(CXX) $(CXXFLAGS) example_benchmark_test.cpp -o $(BENCHMARK_TEST)

# Stress test
$(STRESS_TEST): example_stress_test.cpp hala_stress_test.hpp
	@echo "Compiling stress test..."
	$(CXX) $(CXXFLAGS) $(LDFLAGS) example_stress_test.cpp -o $(STRESS_TEST)

# Regression test
$(REGRESSION_TEST): example_regression_test.cpp hala_regression_test.hpp hala_test_framework.hpp
	@echo "Compiling regression test..."
	$(CXX) $(CXXFLAGS) example_regression_test.cpp -o $(REGRESSION_TEST)

# Example aliases
example_framework: $(FRAMEWORK_TEST)
example_benchmark: $(BENCHMARK_TEST)
example_stress: $(STRESS_TEST)
example_regression: $(REGRESSION_TEST)

# Core module tests
$(NUMERICAL_TEST): test_numerical_computing.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling numerical computing test..."
	$(CXX) $(CXXFLAGS) test_numerical_computing.cpp -o $(NUMERICAL_TEST) $(LDFLAGS)

$(LINALG_TEST): test_linear_algebra.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling linear algebra test..."
	$(CXX) $(CXXFLAGS) test_linear_algebra.cpp -o $(LINALG_TEST) $(LDFLAGS)

$(SPARSE_TEST): test_sparse_matrix.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling sparse matrix test..."
	$(CXX) $(CXXFLAGS) test_sparse_matrix.cpp -o $(SPARSE_TEST) $(LDFLAGS)

$(ODE_TEST): test_ode_solvers.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling ODE solvers test..."
	$(CXX) $(CXXFLAGS) test_ode_solvers.cpp -o $(ODE_TEST) $(LDFLAGS)

$(OPTIM_TEST): test_optimization.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling optimization test..."
	$(CXX) $(CXXFLAGS) test_optimization.cpp -o $(OPTIM_TEST) $(LDFLAGS)

$(STATS_TEST): test_statistics.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling statistics test..."
	$(CXX) $(CXXFLAGS) test_statistics.cpp -o $(STATS_TEST) $(LDFLAGS)

# Engineering simulation tests
$(GIS_TEST): test_gis_module.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling GIS module test..."
	$(CXX) $(CXXFLAGS) test_gis_module.cpp -o $(GIS_TEST) $(LDFLAGS)

$(CFD_TEST): test_cfd_module.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling CFD module test..."
	$(CXX) $(CXXFLAGS) test_cfd_module.cpp -o $(CFD_TEST) $(LDFLAGS)

$(EM_TEST): test_electromagnetics.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling electromagnetics test..."
	$(CXX) $(CXXFLAGS) test_electromagnetics.cpp -o $(EM_TEST) $(LDFLAGS)

$(CIRCUIT_TEST): test_circuit_simulation.cpp hala_test_framework.hpp hala_numerical_test.hpp
	@echo "Compiling circuit simulation test..."
	$(CXX) $(CXXFLAGS) test_circuit_simulation.cpp -o $(CIRCUIT_TEST) $(LDFLAGS)

# Algorithm library tests
$(GRAPH_TEST): test_graph_algorithms.cpp hala_test_framework.hpp
	@echo "Compiling graph algorithms test..."
	$(CXX) $(CXXFLAGS) test_graph_algorithms.cpp -o $(GRAPH_TEST) $(LDFLAGS)

# Integration and performance tests
$(INTEGRATION_TEST): test_integration.cpp hala_test_framework.hpp hala_benchmark.hpp
	@echo "Compiling integration test..."
	$(CXX) $(CXXFLAGS) test_integration.cpp -o $(INTEGRATION_TEST) $(LDFLAGS)

$(PERF_REGRESSION_TEST): test_performance_regression.cpp hala_test_framework.hpp hala_benchmark.hpp hala_regression_test.hpp
	@echo "Compiling performance regression test..."
	$(CXX) $(CXXFLAGS) test_performance_regression.cpp -o $(PERF_REGRESSION_TEST) $(LDFLAGS)

$(MEMORY_TEST): test_memory_leaks.cpp hala_test_framework.hpp hala_stress_test.hpp
	@echo "Compiling memory leak test..."
	$(CXX) $(CXXFLAGS) test_memory_leaks.cpp -o $(MEMORY_TEST) $(LDFLAGS)

# Run all tests
run: all
	@echo ""
	@echo "========================================"
	@echo "  Running All HaLa Tests"
	@echo "========================================"
	@mkdir -p $(TEST_RESULTS_DIR)
	@echo ""
	@echo "--- Framework Tests ---"
	@./$(FRAMEWORK_TEST) || true
	@echo ""
	@echo "--- Core Module Tests ---"
	@./$(NUMERICAL_TEST) || true
	@./$(LINALG_TEST) || true
	@./$(SPARSE_TEST) || true
	@./$(ODE_TEST) || true
	@./$(OPTIM_TEST) || true
	@./$(STATS_TEST) || true
	@echo ""
	@echo "--- Engineering Simulation Tests ---"
	@./$(GIS_TEST) || true
	@./$(CFD_TEST) || true
	@./$(EM_TEST) || true
	@./$(CIRCUIT_TEST) || true
	@echo ""
	@echo "--- Algorithm Library Tests ---"
	@./$(GRAPH_TEST) || true
	@echo ""
	@echo "--- Integration Tests ---"
	@./$(INTEGRATION_TEST) || true
	@echo ""
	@echo "--- Performance Tests ---"
	@./$(PERF_REGRESSION_TEST) || true
	@echo ""
	@echo "--- Memory Tests ---"
	@./$(MEMORY_TEST) || true
	@echo ""
	@echo "--- Benchmark Tests ---"
	@./$(BENCHMARK_TEST) || true
	@echo ""
	@echo "--- Stress Tests ---"
	@./$(STRESS_TEST) || true
	@echo ""
	@echo "--- Regression Tests ---"
	@./$(REGRESSION_TEST) || true
	@echo ""
	@echo "========================================"
	@echo "  All Tests Completed"
	@echo "========================================"

# Run example tests
run-examples: examples
	@echo ""
	@echo "========================================"
	@echo "  Running Example Tests"
	@echo "========================================"
	@mkdir -p $(TEST_RESULTS_DIR)
	@echo ""
	@echo "--- Framework Examples ---"
	@./example_framework || true
	@echo ""
	@echo "--- Benchmark Examples ---"
	@./example_benchmark || true
	@echo ""
	@echo "--- Stress Examples ---"
	@./example_stress || true
	@echo ""
	@echo "--- Regression Examples ---"
	@./example_regression || true
	@echo ""
	@echo "========================================"
	@echo "  Examples Completed"
	@echo "========================================"

# Run only framework tests
run-framework: $(FRAMEWORK_TEST)
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(FRAMEWORK_TEST)

# Run only benchmark tests
run-benchmark: $(BENCHMARK_TEST)
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(BENCHMARK_TEST)

# Run only stress tests
run-stress: $(STRESS_TEST)
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(STRESS_TEST)

# Run only regression tests
run-regression: $(REGRESSION_TEST)
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(REGRESSION_TEST)

# Run core module tests
run-core: $(CORE_TESTS)
	@echo "Running core module tests..."
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(NUMERICAL_TEST) || true
	@./$(LINALG_TEST) || true
	@./$(SPARSE_TEST) || true
	@./$(ODE_TEST) || true
	@./$(OPTIM_TEST) || true
	@./$(STATS_TEST) || true

# Run engineering simulation tests
run-engineering: $(ENGINEERING_TESTS)
	@echo "Running engineering simulation tests..."
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(GIS_TEST) || true
	@./$(CFD_TEST) || true
	@./$(EM_TEST) || true
	@./$(CIRCUIT_TEST) || true

# Run algorithm library tests
run-algorithms: $(ALGORITHM_TESTS)
	@echo "Running algorithm library tests..."
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(GRAPH_TEST) || true

# Run system tests (integration, performance, memory)
run-system: $(SYSTEM_TESTS)
	@echo "Running system tests..."
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(INTEGRATION_TEST) || true
	@./$(PERF_REGRESSION_TEST) || true
	@./$(MEMORY_TEST) || true

# Run quick tests (fast subset)
run-quick: $(NUMERICAL_TEST) $(LINALG_TEST) $(GRAPH_TEST)
	@echo "Running quick test suite..."
	@mkdir -p $(TEST_RESULTS_DIR)
	@./$(NUMERICAL_TEST) || true
	@./$(LINALG_TEST) || true
	@./$(GRAPH_TEST) || true

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	@rm -f $(ALL_TESTS) $(EXAMPLE_TESTS)
	@rm -rf $(TEST_RESULTS_DIR)
	@rm -f *.o
	@echo "Clean complete!"

# Clean only test results
clean-results:
	@echo "Cleaning test results..."
	@rm -rf $(TEST_RESULTS_DIR)
	@echo "Test results cleaned!"

# Help target
help:
	@echo "HaLa Test Framework - Makefile Help"
	@echo ""
	@echo "Available targets:"
	@echo "  all              - Compile all tests (default)"
	@echo "  examples         - Compile all example tests"
	@echo ""
	@echo "Run targets:"
	@echo "  run              - Compile and run all tests"
	@echo "  run-examples     - Compile and run example tests"
	@echo "  run-framework    - Run only framework tests"
	@echo "  run-benchmark    - Run only benchmark tests"
	@echo "  run-stress       - Run only stress tests"
	@echo "  run-regression   - Run only regression tests"
	@echo "  run-core         - Run core module tests (numerical, linalg, etc.)"
	@echo "  run-engineering  - Run engineering simulation tests (GIS, CFD, etc.)"
	@echo "  run-algorithms   - Run algorithm library tests (graph, etc.)"
	@echo "  run-system       - Run system tests (integration, performance, memory)"
	@echo "  run-quick        - Run quick test suite (fast subset)"
	@echo ""
	@echo "Build variants:"
	@echo "  debug            - Build with debug symbols"
	@echo "  release          - Build with optimizations"
	@echo "  sanitize         - Build with address/undefined sanitizers"
	@echo ""
	@echo "Utility targets:"
	@echo "  clean            - Remove all build artifacts and test results"
	@echo "  clean-results    - Remove only test results"
	@echo "  config           - Show build configuration"
	@echo "  check-compiler   - Verify compiler availability"
	@echo "  help             - Show this help message"
	@echo ""
	@echo "Test categories:"
	@echo "  Core modules:        $(CORE_TESTS)"
	@echo "  Engineering:         $(ENGINEERING_TESTS)"
	@echo "  Algorithms:          $(ALGORITHM_TESTS)"
	@echo "  System:              $(SYSTEM_TESTS)"
	@echo ""
	@echo "Examples:"
	@echo "  make                    # Compile all tests"
	@echo "  make run                # Compile and run all tests"
	@echo "  make run-core           # Run only core module tests"
	@echo "  make run-quick          # Run quick test suite"
	@echo "  make debug run          # Build with debug and run"
	@echo "  make clean              # Clean everything"
	@echo ""
	@echo "Compiler: $(CXX)"
	@echo "Flags: $(CXXFLAGS)"
	@echo "Linker flags: $(LDFLAGS)"

# Check if compiler is available
check-compiler:
	@which $(CXX) > /dev/null || (echo "Error: $(CXX) not found!" && exit 1)
	@echo "Compiler check: OK ($(CXX))"

# Verbose build
verbose: CXXFLAGS += -v
verbose: all

# Debug build
debug: CXXFLAGS += -g -DDEBUG
debug: all

# Release build with optimizations
release: CXXFLAGS += -O3 -DNDEBUG
release: all

# Build with sanitizers (for debugging)
sanitize: CXXFLAGS += -fsanitize=address -fsanitize=undefined -g
sanitize: LDFLAGS += -fsanitize=address -fsanitize=undefined
sanitize: all

# Show build configuration
config:
	@echo "Build Configuration:"
	@echo "  CXX:      $(CXX)"
	@echo "  CXXFLAGS: $(CXXFLAGS)"
	@echo "  LDFLAGS:  $(LDFLAGS)"
	@echo "  Tests:    $(ALL_TESTS)"
