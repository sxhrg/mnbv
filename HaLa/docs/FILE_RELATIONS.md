# HaLa File Relations

Generated after cleanup. Format: `path | layer | relationship`.

pyproject.toml | build | Python package metadata and build backend declaration
Makefile | build | developer convenience wrapper over CMake, Cargo, Zig and pytest
LICENSE | meta | project license file
README.md | meta | repository entry summary and current cleanup status
setup.py | build | Python extension build entry that drives the top-level CMake graph
Cargo.toml | build | root Cargo workspace manifest for Rust crates
CMakeLists.txt | build | top-level native build graph for C/C++ and optional Rust/Zig integration
zigsrc/src/stats/mcmc.zig | zig-domain | experimental Zig module for stats
zigsrc/src/stats/distributions.zig | zig-domain | experimental Zig module for stats
zigsrc/src/ml/algorithms.zig | zig-domain | experimental Zig module for ml
zigsrc/src/comm/digital.zig | zig-domain | experimental Zig module for comm
zigsrc/src/comm/advanced.zig | zig-domain | experimental Zig module for comm
zigsrc/src/sparse/matrix.zig | zig-domain | experimental Zig module for sparse
zigsrc/src/audio/io.zig | zig-domain | experimental Zig module for audio
zigsrc/src/exports.zig | zig-export | export root for Zig experiments
cmake/HalaZig.cmake | cmake-helper | helper module imported by the top-level CMake build graph
cmake/HalaPlatform.cmake | cmake-helper | helper module imported by the top-level CMake build graph
cmake/HalaCompilerFlags.cmake | cmake-helper | helper module imported by the top-level CMake build graph
cmake/HalaCargo.cmake | cmake-helper | helper module imported by the top-level CMake build graph
zigsrc/src/array/tensor.zig | zig-domain | experimental Zig module for array
zigsrc/src/array/memory.zig | zig-domain | experimental Zig module for array
zigsrc/src/array/dtype.zig | zig-domain | experimental Zig module for array
zigsrc/build.zig | zig-build | Zig build entry for the experimental acceleration layer
tests/__init__.py | python-test | regression test against the public Python API surface
tests/test_symbolic.py | python-test | regression test against the public Python API surface
tests/test_stats_advanced.py | python-test | regression test against the public Python API surface
tests/test_stats.py | python-test | regression test against the public Python API surface
tests/test_simulate.py | python-test | regression test against the public Python API surface
tests/test_signal.py | python-test | regression test against the public Python API surface
tests/test_robust.py | python-test | regression test against the public Python API surface
tests/test_parallel_advanced.py | python-test | regression test against the public Python API surface
tests/test_optim_advanced.py | python-test | regression test against the public Python API surface
tests/test_optimize.py | python-test | regression test against the public Python API surface
tests/test_numeric.py | python-test | regression test against the public Python API surface
tests/test_notebook.py | python-test | regression test against the public Python API surface
tests/test_nonlinear.py | python-test | regression test against the public Python API surface
tests/test_mpc.py | python-test | regression test against the public Python API surface
tests/test_integrate.py | python-test | regression test against the public Python API surface
tests/test_image_advanced.py | python-test | regression test against the public Python API surface
tests/test_hala_python.py | python-test | regression test against the public Python API surface
tests/test_fft.py | python-test | regression test against the public Python API surface
tests/test_dl_advanced.py | python-test | regression test against the public Python API surface
tests/test_dl.py | python-test | regression test against the public Python API surface
tests/test_control.py | python-test | regression test against the public Python API surface
tests/test_adaptive.py | python-test | regression test against the public Python API surface
tests/conftest.py | python-test | regression test against the public Python API surface
examples/20_advanced_optimization.py | example | example script demonstrating the public Python API
zigsrc/src/simulate/engine.zig | zig-domain | experimental Zig module for simulate
zigsrc/src/image/processing.zig | zig-domain | experimental Zig module for image
examples/19_computational_geometry.py | example | example script demonstrating the public Python API
examples/18_monte_carlo_simulation.py | example | example script demonstrating the public Python API
examples/17_time_series_analysis.py | example | example script demonstrating the public Python API
examples/16_machine_learning_neural_networks.py | example | example script demonstrating the public Python API
examples/15_image_processing_frequency_filtering.py | example | example script demonstrating the public Python API
examples/14_pde_numerical_methods.py | example | example script demonstrating the public Python API
examples/13_statistical_analysis_hypothesis_testing.py | example | example script demonstrating the public Python API
examples/12_control_systems_analysis.py | example | example script demonstrating the public Python API
examples/11_optimization_algorithms_comparison.py | example | example script demonstrating the public Python API
examples/10_signal_processing_fft_filtering.py | example | example script demonstrating the public Python API
examples/09_symbolic_numeric_integration.py | example | example script demonstrating the public Python API
examples/08_comprehensive_demo.py | example | example script demonstrating the public Python API
examples/07_control_system.py | example | example script demonstrating the public Python API
examples/06_fft_signal.py | example | example script demonstrating the public Python API
examples/05_optimization.py | example | example script demonstrating the public Python API
examples/04_integration_ode.py | example | example script demonstrating the public Python API
examples/03_visualization.py | example | example script demonstrating the public Python API
examples/02_symbolic_computation.py | example | example script demonstrating the public Python API
examples/01_numeric_basics.py | example | example script demonstrating the public Python API
zigsrc/src/image/advanced.zig | zig-domain | experimental Zig module for image
zigsrc/src/control/systems.zig | zig-domain | experimental Zig module for control
zigsrc/src/control/advanced.zig | zig-domain | experimental Zig module for control
zigsrc/src/broadcast/rules.zig | zig-domain | experimental Zig module for broadcast
docs/PROJECT_MAP.md | docs | repository map describing directory responsibilities and call paths
docs/FILE_RELATIONS.md | docs | generated file-by-file inventory of layers and roles
docs/ARCHITECTURE_DEEP_DIVE.md | docs | reality-based architecture explanation after cleanup
docs/API_SPECIFICATION.md | docs | public interface boundary and placement rules
zigsrc/src/dl/layers.zig | zig-domain | experimental Zig module for dl
zigsrc/src/dl/autograd.zig | zig-domain | experimental Zig module for dl
zigsrc/src/cv/vision.zig | zig-domain | experimental Zig module for cv
zigsrc/src/finance/quant.zig | zig-domain | experimental Zig module for finance
zigsrc/src/finance/advanced.zig | zig-domain | experimental Zig module for finance
zigsrc/src/exports_shared.zig | zig-export | shared-library export entry for Zig experiments
src/hala/__init__.py | python-entry | package root and lazy loader for domain modules
src/hala/_c_bridge.py | python-bridge | ctypes bridge from Python modules to the hala_c shared library
src/hala/_bindings.py | python-bridge | native backend detector used by Python package entrypoints
zigsrc/src/geometry/computational.zig | zig-domain | experimental Zig module for geometry
zigsrc/src/gpu/backend.zig | zig-domain | experimental Zig module for gpu
zigsrc/src/simd/ops.zig | zig-domain | experimental Zig module for simd
csrc/tests/test_special.cpp | c-test | native C/C++ test or test helper
csrc/tests/test_linalg.cpp | c-test | native C/C++ test or test helper
csrc/tests/test_fft.cpp | c-test | native C/C++ test or test helper
csrc/tests/test_array.c | c-test | native C/C++ test or test helper
csrc/tests/hala_test.h | c-test | native C/C++ test or test helper
csrc/tests/CMakeLists.txt | c-test | native C/C++ test or test helper
csrc/legacy/hala_text.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_symbolic_poly.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_symbolic.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_stats_timeseries.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_stats_bayesian.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_stats_advanced.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_special.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_sparse.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_simulate.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_signal_win_filt.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_signal_spectral_wavelet.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_signal_advanced.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_robotics.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_physics.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_pde.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_parallel_pool.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_parallel_algo.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_parallel.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_optim_global.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_optim_convex.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_optim_advanced.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_numeric_util.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_numeric_poly.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_numeric_ode.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_numeric_interp.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_numeric_integrate.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_numeric_diff_root.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_numeric_advanced.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_ml.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_linalg_sparse.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_linalg_advanced.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_linalg.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_image_transforms.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_image_segmentation.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_image_morphology.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_image_hdr.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_image_filters.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_image_features.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_graph_core.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_graph_advanced.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_graph.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_gpu.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_geometry.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_finance_risk.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_finance_options.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_finance_fixed_income.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_finance.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_fft.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_fem_advanced.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_fem.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_domains.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_dl_optim_init.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_dl_layers.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_dl_autograd.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_dl_activations_losses.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_dl.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_cv.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_core_special.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_core_rootfinding.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_control.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_comm.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_circuit.c | c-legacy | legacy compatibility C source kept for current ABI coverage
csrc/legacy/hala_audio.c | c-legacy | legacy compatibility C source kept for current ABI coverage
zigsrc/src/parallel/threadpool.zig | zig-domain | experimental Zig module for parallel
src/hala/visualization/__init__.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/scientific.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/plot3d.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/plot2d.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/interactive.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/figure.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/export.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/dashboard.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/core.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
src/hala/visualization/animation.py | python-domain | public Python module for visualization; API, orchestration or pure-Python fallback above native layers
zigsrc/src/signal/wavelets.zig | zig-domain | experimental Zig module for signal
zigsrc/src/signal/dsp.zig | zig-domain | experimental Zig module for signal
csrc/bindings/CMakeLists.txt | c-pybind | pybind11 bridge exposing native C/C++ code to Python
csrc/bindings/hala_bindings.cpp | c-pybind | pybind11 bridge exposing native C/C++ code to Python
csrc/core/hala_elementwise.c | c-core | primary C runtime source shared by native libraries
csrc/core/hala_dtype.c | c-core | primary C runtime source shared by native libraries
csrc/core/hala_broadcast.c | c-core | primary C runtime source shared by native libraries
csrc/core/hala_array.c | c-core | primary C runtime source shared by native libraries
csrc/CMakeLists.txt | native-build | native-only compatibility build entry that mirrors the main CMake graph
csrc/core/hala_memory.c | c-core | primary C runtime source shared by native libraries
csrc/core/hala_matmul.c | c-core | primary C runtime source shared by native libraries
csrc/core/hala_init.c | c-core | primary C runtime source shared by native libraries
csrc/core/hala_reduce.c | c-core | primary C runtime source shared by native libraries
csrc/core/hala_simd.c | c-core | primary C runtime source shared by native libraries
zigsrc/src/robotics/planning.zig | zig-domain | experimental Zig module for robotics
zigsrc/src/robotics/kinematics.zig | zig-domain | experimental Zig module for robotics
rsrc/hala-dl/src/lib.rs | rust-crate | crate root for Rust crate hala-dl
rsrc/hala-dl/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-dl
zigsrc/src/optim/optimizer.zig | zig-domain | experimental Zig module for optim
zigsrc/src/optim/advanced.zig | zig-domain | experimental Zig module for optim
rsrc/hala-ml/src/lib.rs | rust-crate | crate root for Rust crate hala-ml
rsrc/hala-ml/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-ml
csrc/audio/dsp.c | c-domain | primary native C/C++ implementation for audio
csrc/include/hala_graph.h | c-header | public C header participating in the native ABI
csrc/include/hala_finance.h | c-header | public C header participating in the native ABI
csrc/include/hala_fft.h | c-header | public C header participating in the native ABI
csrc/include/hala_fem.h | c-header | public C header participating in the native ABI
csrc/include/hala_dtype.h | c-header | public C header participating in the native ABI
csrc/include/hala_dl_full.h | c-header | public C header participating in the native ABI
csrc/include/hala_circuit.h | c-header | public C header participating in the native ABI
csrc/include/hala_audio.h | c-header | public C header participating in the native ABI
csrc/include/hala_array.h | c-header | public C header participating in the native ABI
csrc/include/hala_algorithms.h | c-header | public C header participating in the native ABI
csrc/include/hala.h | c-header | public C header participating in the native ABI
csrc/include/hala_ops.h | c-header | public C header participating in the native ABI
csrc/include/hala_ode.h | c-header | public C header participating in the native ABI
csrc/include/hala_numeric.h | c-header | public C header participating in the native ABI
csrc/include/hala_memory.h | c-header | public C header participating in the native ABI
csrc/include/hala_linalg.h | c-header | public C header participating in the native ABI
csrc/include/hala_image.h | c-header | public C header participating in the native ABI
csrc/include/hala_platform.h | c-header | public C header participating in the native ABI
csrc/include/hala_parallel.h | c-header | public C header participating in the native ABI
csrc/include/hala_optim.h | c-header | public C header participating in the native ABI
csrc/include/hala_signal_full.h | c-header | public C header participating in the native ABI
csrc/include/hala_signal.h | c-header | public C header participating in the native ABI
csrc/include/hala_simd.h | c-header | public C header participating in the native ABI
csrc/include/hala_stats.h | c-header | public C header participating in the native ABI
csrc/include/hala_special.h | c-header | public C header participating in the native ABI
csrc/include/hala_sparse.h | c-header | public C header participating in the native ABI
rsrc/hala-text/src/lib.rs | rust-crate | crate root for Rust crate hala-text
rsrc/hala-text/src/advanced.rs | rust-crate | internal Rust module for crate hala-text
rsrc/hala-text/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-text
src/hala/text/__init__.py | python-domain | public Python module for text; API, orchestration or pure-Python fallback above native layers
src/hala/text/vectorization.py | python-domain | public Python module for text; API, orchestration or pure-Python fallback above native layers
src/hala/text/preprocessing.py | python-domain | public Python module for text; API, orchestration or pure-Python fallback above native layers
src/hala/text/nlp.py | python-domain | public Python module for text; API, orchestration or pure-Python fallback above native layers
src/hala/text/analysis.py | python-domain | public Python module for text; API, orchestration or pure-Python fallback above native layers
rsrc/hala-geometry/src/lib.rs | rust-crate | crate root for Rust crate hala-geometry
rsrc/hala-geometry/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-geometry
csrc/fft/rfft.cpp | c-domain | primary native C/C++ implementation for fft
csrc/fft/fft_nd.cpp | c-domain | primary native C/C++ implementation for fft
csrc/fft/cooley_tukey.cpp | c-domain | primary native C/C++ implementation for fft
csrc/fft/bluestein.cpp | c-domain | primary native C/C++ implementation for fft
zigsrc/src/numeric/rootfinding.zig | zig-domain | experimental Zig module for numeric
zigsrc/src/numeric/ode.zig | zig-domain | experimental Zig module for numeric
zigsrc/src/numeric/interpolation.zig | zig-domain | experimental Zig module for numeric
zigsrc/src/numeric/integration.zig | zig-domain | experimental Zig module for numeric
csrc/Makefile | native-build | native-only convenience make entry
csrc/stats/regression.cpp | c-domain | primary native C/C++ implementation for stats
csrc/stats/hypothesis.cpp | c-domain | primary native C/C++ implementation for stats
csrc/stats/distributions.cpp | c-domain | primary native C/C++ implementation for stats
zigsrc/src/physics/simulation.zig | zig-domain | experimental Zig module for physics
zigsrc/src/physics/advanced.zig | zig-domain | experimental Zig module for physics
csrc/optim/newton.cpp | c-domain | primary native C/C++ implementation for optim
csrc/optim/nelder_mead.cpp | c-domain | primary native C/C++ implementation for optim
csrc/optim/lbfgs.cpp | c-domain | primary native C/C++ implementation for optim
csrc/optim/constrained.cpp | c-domain | primary native C/C++ implementation for optim
csrc/image/conv2d.cpp | c-domain | primary native C/C++ implementation for image
csrc/image/histogram.cpp | c-domain | primary native C/C++ implementation for image
csrc/image/transform.cpp | c-domain | primary native C/C++ implementation for image
csrc/image/morphology.cpp | c-domain | primary native C/C++ implementation for image
rsrc/hala-linalg/src/lib.rs | rust-crate | crate root for Rust crate hala-linalg
rsrc/hala-linalg/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-linalg
csrc/signal/window.cpp | c-domain | primary native C/C++ implementation for signal
csrc/signal/spectral.cpp | c-domain | primary native C/C++ implementation for signal
csrc/signal/filter_design.cpp | c-domain | primary native C/C++ implementation for signal
csrc/signal/convolution.cpp | c-domain | primary native C/C++ implementation for signal
csrc/sparse/iterative.cpp | c-domain | primary native C/C++ implementation for sparse
csrc/sparse/formats.cpp | c-domain | primary native C/C++ implementation for sparse
csrc/sparse/spmv.cpp | c-domain | primary native C/C++ implementation for sparse
src/hala/symbolic/__init__.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/units.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/solvers_pure.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/solvers.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/polynomial.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/ode_solver.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/matrix_integration.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/expr_ops.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/expression.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/core.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/codegen.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/calculus_pure.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/calculus.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/assumptions.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/algebra_pure.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
src/hala/symbolic/algebra.py | python-domain | public Python module for symbolic; API, orchestration or pure-Python fallback above native layers
rsrc/hala-finance/src/lib.rs | rust-crate | crate root for Rust crate hala-finance
rsrc/hala-finance/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-finance
csrc/linalg/svd.cpp | c-domain | primary native C/C++ implementation for linalg
csrc/linalg/solve.cpp | c-domain | primary native C/C++ implementation for linalg
csrc/ode/rk4.cpp | c-domain | primary native C/C++ implementation for ode
csrc/ode/dopri5.cpp | c-domain | primary native C/C++ implementation for ode
csrc/ode/bdf.cpp | c-domain | primary native C/C++ implementation for ode
csrc/ode/adams.cpp | c-domain | primary native C/C++ implementation for ode
csrc/linalg/qr.cpp | c-domain | primary native C/C++ implementation for linalg
csrc/linalg/lu.cpp | c-domain | primary native C/C++ implementation for linalg
csrc/linalg/eigen.cpp | c-domain | primary native C/C++ implementation for linalg
csrc/linalg/cholesky.cpp | c-domain | primary native C/C++ implementation for linalg
csrc/special/gamma.cpp | c-domain | primary native C/C++ implementation for special
csrc/special/erf.cpp | c-domain | primary native C/C++ implementation for special
csrc/special/elliptic.cpp | c-domain | primary native C/C++ implementation for special
csrc/special/bessel.cpp | c-domain | primary native C/C++ implementation for special
rsrc/hala-cv/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-cv
rsrc/hala-image/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-image
rsrc/hala-symbolic/src/lib.rs | rust-crate | crate root for Rust crate hala-symbolic
rsrc/hala-symbolic/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-symbolic
src/hala/stats/__init__.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/timeseries.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/survival.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/regression.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/multivariate.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/mixture.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/mcmc.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/hypothesis.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/distributions.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/descriptive.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/copula.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/bayesian.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
src/hala/stats/arima.py | python-domain | public Python module for stats; API, orchestration or pure-Python fallback above native layers
rsrc/hala-image/src/lib.rs | rust-crate | crate root for Rust crate hala-image
rsrc/hala-csrc-ffi/src/lib.rs | rust-ffi | crate root for Rust-to-C FFI bridging
rsrc/hala-csrc-ffi/Cargo.toml | rust-ffi | Cargo manifest for the Rust-to-C bridge crate
rsrc/hala-csrc-ffi/build.rs | rust-ffi | build or support file for Rust-to-C FFI bridging
rsrc/hala-control/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-control
rsrc/hala-fem/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-fem
rsrc/hala-comm/src/lib.rs | rust-crate | crate root for Rust crate hala-comm
rsrc/hala-comm/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-comm
rsrc/hala-graph/src/lib.rs | rust-crate | crate root for Rust crate hala-graph
rsrc/hala-common/build.rs | rust-common | shared Rust support module reused by multiple crates
rsrc/hala-common/Cargo.toml | rust-common | Cargo manifest for the shared Rust support crate
rsrc/hala-graph/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-graph
src/hala/graph/__init__.py | python-domain | public Python module for graph; API, orchestration or pure-Python fallback above native layers
rsrc/hala-cv/src/lib.rs | rust-crate | crate root for Rust crate hala-cv
src/hala/graph/metrics.py | python-domain | public Python module for graph; API, orchestration or pure-Python fallback above native layers
src/hala/graph/generators.py | python-domain | public Python module for graph; API, orchestration or pure-Python fallback above native layers
src/hala/graph/flow.py | python-domain | public Python module for graph; API, orchestration or pure-Python fallback above native layers
src/hala/graph/core.py | python-domain | public Python module for graph; API, orchestration or pure-Python fallback above native layers
src/hala/graph/coloring.py | python-domain | public Python module for graph; API, orchestration or pure-Python fallback above native layers
src/hala/graph/algorithms.py | python-domain | public Python module for graph; API, orchestration or pure-Python fallback above native layers
src/hala/ode/__init__.py | python-domain | public Python module for ode; API, orchestration or pure-Python fallback above native layers
src/hala/ode/stiff.py | python-domain | public Python module for ode; API, orchestration or pure-Python fallback above native layers
src/hala/ode/solvers.py | python-domain | public Python module for ode; API, orchestration or pure-Python fallback above native layers
src/hala/ode/adaptive.py | python-domain | public Python module for ode; API, orchestration or pure-Python fallback above native layers
src/hala/sparse/__init__.py | python-domain | public Python module for sparse; API, orchestration or pure-Python fallback above native layers
rsrc/hala-stats/src/lib.rs | rust-crate | crate root for Rust crate hala-stats
src/hala/sparse/utils.py | python-domain | public Python module for sparse; API, orchestration or pure-Python fallback above native layers
src/hala/sparse/reorder.py | python-domain | public Python module for sparse; API, orchestration or pure-Python fallback above native layers
src/hala/sparse/linalg.py | python-domain | public Python module for sparse; API, orchestration or pure-Python fallback above native layers
src/hala/sparse/graph.py | python-domain | public Python module for sparse; API, orchestration or pure-Python fallback above native layers
src/hala/sparse/formats_ext.py | python-domain | public Python module for sparse; API, orchestration or pure-Python fallback above native layers
src/hala/sparse/formats.py | python-domain | public Python module for sparse; API, orchestration or pure-Python fallback above native layers
rsrc/hala-stats/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-stats
src/hala/core/__init__.py | python-core | public export surface for configuration and backend helpers
src/hala/core/config.py | python-core | global configuration schema and persistence logic
src/hala/core/backend.py | python-core | Python execution backend manager and backend status model
rsrc/hala-circuit/src/lib.rs | rust-crate | crate root for Rust crate hala-circuit
rsrc/hala-control/src/lib.rs | rust-crate | crate root for Rust crate hala-control
rsrc/hala-circuit/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-circuit
rsrc/hala-fem/src/lib.rs | rust-crate | crate root for Rust crate hala-fem
rsrc/hala-common/src/lib.rs | rust-common | crate root for shared Rust support code
rsrc/hala-common/src/ffi.rs | rust-common | shared Rust support module reused by multiple crates
rsrc/hala-common/src/error.rs | rust-common | shared Rust support module reused by multiple crates
rsrc/hala-common/src/dtype.rs | rust-common | shared Rust support module reused by multiple crates
rsrc/hala-common/src/array.rs | rust-common | shared Rust support module reused by multiple crates
src/hala/circuit/__init__.py | python-domain | public Python module for circuit; API, orchestration or pure-Python fallback above native layers
src/hala/circuit/transient.py | python-domain | public Python module for circuit; API, orchestration or pure-Python fallback above native layers
src/hala/circuit/netlist.py | python-domain | public Python module for circuit; API, orchestration or pure-Python fallback above native layers
src/hala/circuit/filters.py | python-domain | public Python module for circuit; API, orchestration or pure-Python fallback above native layers
src/hala/circuit/components.py | python-domain | public Python module for circuit; API, orchestration or pure-Python fallback above native layers
src/hala/circuit/analysis.py | python-domain | public Python module for circuit; API, orchestration or pure-Python fallback above native layers
src/hala/ml/__init__.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/unsupervised.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/supervised.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/regression.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/preprocessing.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/model_selection.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/metrics.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/ensemble.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/decomposition.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/clustering.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
src/hala/ml/classification.py | python-domain | public Python module for ml; API, orchestration or pure-Python fallback above native layers
rsrc/hala-sparse/src/lib.rs | rust-crate | crate root for Rust crate hala-sparse
rsrc/hala-sparse/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-sparse
src/hala/gpu/__init__.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/audio/__init__.py | python-domain | public Python module for audio; API, orchestration or pure-Python fallback above native layers
src/hala/control/__init__.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/timeresp.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/robust.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/rlocus.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/nonlinear.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/mpc.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/freqresp.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/design.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/core.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/connect.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/analysis.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/control/adaptive.py | python-domain | public Python module for control; API, orchestration or pure-Python fallback above native layers
src/hala/gpu/parallel.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/gpu/neural.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/gpu/linalg.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/gpu/kernels.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/gpu/fft.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/gpu/backend.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/gpu/array.py | python-domain | public Python module for gpu; API, orchestration or pure-Python fallback above native layers
src/hala/audio/synthesis.py | python-domain | public Python module for audio; API, orchestration or pure-Python fallback above native layers
src/hala/audio/spectrum.py | python-domain | public Python module for audio; API, orchestration or pure-Python fallback above native layers
src/hala/audio/io.py | python-domain | public Python module for audio; API, orchestration or pure-Python fallback above native layers
src/hala/audio/filters.py | python-domain | public Python module for audio; API, orchestration or pure-Python fallback above native layers
src/hala/audio/effects.py | python-domain | public Python module for audio; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/__init__.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/solver.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/physical.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/monte_carlo.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/modelica.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/discrete_event.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/core.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/components.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/blockdiagram.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/simulate/analysis.py | python-domain | public Python module for simulate; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/__init__.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/image/__init__.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/video.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/transform.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/segmentation.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/regionprops.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/morphology.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/medical.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/measure.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/io.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/filters.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/feature.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/image/color.py | python-domain | public Python module for image; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/linalg.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/interpolate.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/backends/__init__.py | python-backend-helper | backend helper namespace
src/hala/backends/_clib.py | python-backend-helper | shared library loader and ctypes signature registry for C symbols
src/hala/backends/_array.py | python-backend-helper | Python-side array helper used by backend glue code
rsrc/hala-simulate/src/lib.rs | rust-crate | crate root for Rust crate hala-simulate
rsrc/hala-simulate/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-simulate
src/hala/linalg/__init__.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/linalg/tensor.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/linalg/svd.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/linalg/sparse.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/linalg/iterative.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/linalg/eigenvalue.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/linalg/decomposition.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/linalg/core.py | python-domain | public Python module for linalg; API, orchestration or pure-Python fallback above native layers
src/hala/finance/__init__.py | python-domain | public Python module for finance; API, orchestration or pure-Python fallback above native layers
src/hala/finance/timeseries.py | python-domain | public Python module for finance; API, orchestration or pure-Python fallback above native layers
src/hala/finance/risk.py | python-domain | public Python module for finance; API, orchestration or pure-Python fallback above native layers
src/hala/finance/portfolio.py | python-domain | public Python module for finance; API, orchestration or pure-Python fallback above native layers
src/hala/finance/options.py | python-domain | public Python module for finance; API, orchestration or pure-Python fallback above native layers
src/hala/finance/fixed_income.py | python-domain | public Python module for finance; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/dae.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/bvp.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/fem/__init__.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/fem/solvers.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/fem/postprocess.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/fem/operators.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/fem/meshes.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/fem/elements.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/fem/core.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/fem/assembly.py | python-domain | public Python module for fem; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/stats/stats_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/spectral.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/special.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/comm/__init__.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/utils.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/ofdm.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/modulation.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/mimo.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/metrics.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/filter.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/coding.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/comm/channel.py | python-domain | public Python module for comm; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/fft.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/cv/__init__.py | python-domain | public Python module for cv; API, orchestration or pure-Python fallback above native layers
src/hala/cv/tracking.py | python-domain | public Python module for cv; API, orchestration or pure-Python fallback above native layers
src/hala/cv/stereo.py | python-domain | public Python module for cv; API, orchestration or pure-Python fallback above native layers
src/hala/cv/optflow.py | python-domain | public Python module for cv; API, orchestration or pure-Python fallback above native layers
src/hala/cv/features.py | python-domain | public Python module for cv; API, orchestration or pure-Python fallback above native layers
src/hala/cv/detection.py | python-domain | public Python module for cv; API, orchestration or pure-Python fallback above native layers
src/hala/cv/calibration.py | python-domain | public Python module for cv; API, orchestration or pure-Python fallback above native layers
src/hala/cli/main.py | python-cli | command-line or REPL entrypoint for the public Python package
src/hala/cli/repl.py | python-cli | command-line or REPL entrypoint for the public Python package
src/hala/numeric/integral_nd.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/integrate.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/optimize.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/matrix.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/cli/__init__.py | python-cli | command-line or REPL entrypoint for the public Python package
src/hala/numeric/pde_fem.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/polynomial/polynomial.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/dl/__init__.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/utils.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/transformer.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/training.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/regularization.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/optimizers.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/models.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/losses.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/layers_advanced.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/layers.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/generative.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/functional.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/autograd.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/augmentation.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/architectures.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/dl/activations.py | python-domain | public Python module for dl; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/interpolate/interpolate.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/signal/emd.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/correlation.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/compressive.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/adaptive.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/resample.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/peak.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/multirate.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/modwt.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/filters_core.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/filters.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/waveforms.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/timefreq.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/streaming.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/spectral_core.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/spectral.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/wavelets_core.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/wavelets.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/windows.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/signal/__init__.py | python-domain | public Python module for signal; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/pde/pde_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/random/random_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/linalg_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/integrate_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/fft_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/optim_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/ode_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/special_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/__init__.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/algorithms/special_extended.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/geometry/curves.py | python-domain | public Python module for geometry; API, orchestration or pure-Python fallback above native layers
src/hala/geometry/algorithms.py | python-domain | public Python module for geometry; API, orchestration or pure-Python fallback above native layers
src/hala/geometry/primitives.py | python-domain | public Python module for geometry; API, orchestration or pure-Python fallback above native layers
src/hala/geometry/__init__.py | python-domain | public Python module for geometry; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/diff/diff_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/signal/signal_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/signal/wavelet_core.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/sparse/iterative_solvers.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
src/hala/numeric/sparse/sparse_matrix.py | python-domain | public Python module for numeric; API, orchestration or pure-Python fallback above native layers
rsrc/hala-signal/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-signal
src/hala/robotics/__init__.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/robotics/transforms.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/robotics/trajectory.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/robotics/sensors.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/robotics/planning.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/robotics/kinematics.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/robotics/dynamics.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/robotics/control.py | python-domain | public Python module for robotics; API, orchestration or pure-Python fallback above native layers
src/hala/notebook/__init__.py | python-domain | public Python module for notebook; API, orchestration or pure-Python fallback above native layers
src/hala/notebook/widgets.py | python-domain | public Python module for notebook; API, orchestration or pure-Python fallback above native layers
src/hala/notebook/export.py | python-domain | public Python module for notebook; API, orchestration or pure-Python fallback above native layers
src/hala/notebook/display.py | python-domain | public Python module for notebook; API, orchestration or pure-Python fallback above native layers
rsrc/hala-signal/src/lib.rs | rust-crate | crate root for Rust crate hala-signal
src/hala/parallel/async_compute.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/advanced.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/cuda_kernels.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/distributed.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
rsrc/hala-py/Cargo.toml | rust-python-bridge | Cargo manifest for the PyO3 extension crate
src/hala/parallel/gpu.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/pool.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/multiprocess.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/mapreduce.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/threading.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
src/hala/parallel/__init__.py | python-domain | public Python module for parallel; API, orchestration or pure-Python fallback above native layers
rsrc/hala-optim/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-optim
src/hala/physics/__init__.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/thermodynamics.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/relativity.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/quantum.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/optics.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/mechanics.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/fluid.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/electromagnetism.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
src/hala/physics/constants.py | python-domain | public Python module for physics; API, orchestration or pure-Python fallback above native layers
rsrc/hala-numeric/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-numeric
src/hala/optim/__init__.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/unconstrained.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/surrogate.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/stochastic.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/multiobjective.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/minimax.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/linear_programming.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/least_squares.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/integer_prog.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/global_opt.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/convex.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
src/hala/optim/constrained.py | python-domain | public Python module for optim; API, orchestration or pure-Python fallback above native layers
rsrc/hala-notebook/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-notebook
rsrc/hala-robotics/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-robotics
rsrc/hala-physics/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-physics
rsrc/hala-ode/Cargo.toml | rust-crate | Cargo manifest for Rust crate hala-ode
rsrc/hala-optim/src/lib.rs | rust-crate | crate root for Rust crate hala-optim
rsrc/hala-numeric/src/lib.rs | rust-crate | crate root for Rust crate hala-numeric
rsrc/hala-notebook/src/lib.rs | rust-crate | crate root for Rust crate hala-notebook
rsrc/hala-robotics/src/lib.rs | rust-crate | crate root for Rust crate hala-robotics
rsrc/hala-ode/src/lib.rs | rust-crate | crate root for Rust crate hala-ode
rsrc/hala-py/src/py_ml.rs | rust-python-bridge | PyO3 bridge exposing Rust ml functionality to Python
rsrc/hala-py/src/py_linalg.rs | rust-python-bridge | PyO3 bridge exposing Rust linalg functionality to Python
rsrc/hala-py/src/py_image.rs | rust-python-bridge | PyO3 bridge exposing Rust image functionality to Python
rsrc/hala-py/src/py_graph.rs | rust-python-bridge | PyO3 bridge exposing Rust graph functionality to Python
rsrc/hala-py/src/py_geometry.rs | rust-python-bridge | PyO3 bridge exposing Rust geometry functionality to Python
rsrc/hala-py/src/py_finance.rs | rust-python-bridge | PyO3 bridge exposing Rust finance functionality to Python
rsrc/hala-py/src/py_fem.rs | rust-python-bridge | PyO3 bridge exposing Rust fem functionality to Python
rsrc/hala-py/src/py_dl.rs | rust-python-bridge | PyO3 bridge exposing Rust dl functionality to Python
rsrc/hala-py/src/py_cv.rs | rust-python-bridge | PyO3 bridge exposing Rust cv functionality to Python
rsrc/hala-py/src/py_control.rs | rust-python-bridge | PyO3 bridge exposing Rust control functionality to Python
rsrc/hala-py/src/py_comm.rs | rust-python-bridge | PyO3 bridge exposing Rust comm functionality to Python
rsrc/hala-py/src/py_circuit.rs | rust-python-bridge | PyO3 bridge exposing Rust circuit functionality to Python
rsrc/hala-py/src/lib.rs | rust-python-bridge | PyO3 extension glue for the Rust-to-Python surface
rsrc/hala-py/src/py_robotics.rs | rust-python-bridge | PyO3 bridge exposing Rust robotics functionality to Python
rsrc/hala-py/src/py_physics.rs | rust-python-bridge | PyO3 bridge exposing Rust physics functionality to Python
rsrc/hala-py/src/py_optim.rs | rust-python-bridge | PyO3 bridge exposing Rust optim functionality to Python
rsrc/hala-py/src/py_ode.rs | rust-python-bridge | PyO3 bridge exposing Rust ode functionality to Python
rsrc/hala-py/src/py_numeric.rs | rust-python-bridge | PyO3 bridge exposing Rust numeric functionality to Python
rsrc/hala-py/src/py_notebook.rs | rust-python-bridge | PyO3 bridge exposing Rust notebook functionality to Python
rsrc/hala-py/src/py_sparse.rs | rust-python-bridge | PyO3 bridge exposing Rust sparse functionality to Python
rsrc/hala-py/src/py_simulate.rs | rust-python-bridge | PyO3 bridge exposing Rust simulate functionality to Python
rsrc/hala-py/src/py_signal.rs | rust-python-bridge | PyO3 bridge exposing Rust signal functionality to Python
rsrc/hala-py/src/py_symbolic.rs | rust-python-bridge | PyO3 bridge exposing Rust symbolic functionality to Python
rsrc/hala-py/src/py_stats.rs | rust-python-bridge | PyO3 bridge exposing Rust stats functionality to Python
rsrc/hala-py/src/py_text.rs | rust-python-bridge | PyO3 bridge exposing Rust text functionality to Python
rsrc/hala-physics/src/lib.rs | rust-crate | crate root for Rust crate hala-physics
