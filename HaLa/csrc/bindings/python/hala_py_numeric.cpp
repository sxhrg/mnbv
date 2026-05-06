/**
 * hala_py_numeric.cpp - Numeric operations Python bindings
 *
 * Comprehensive bindings for numeric algorithms including:
 * - Linear algebra (BLAS/LAPACK operations)
 * - Sparse matrices
 * - ODE solvers
 * - Optimization
 * - Special functions
 */

#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <pybind11/stl.h>
#include <pybind11/functional.h>

extern "C" {
#include "hala.h"
#include "hala_linalg.h"
#include "hala_linalg_foundation.h"
#include "hala_sparse.h"
#include "hala_ode.h"
#include "hala_optim.h"
#include "hala_special.h"
#include "hala_stats.h"
}

namespace py = pybind11;

namespace hala {
namespace python {

// Forward declaration from core module
class Array;

// ══════════════════════════════════════════════════════════════════
//  Linear Algebra Module
// ══════════════════════════════════════════════════════════════════

void register_linalg_module(py::module_& parent) {
    auto m = parent.def_submodule("linalg", "Linear algebra operations");

    // Budget constants
    m.attr("BUDGET_LU") = py::int_(HALA_LINALG_BUDGET_LU);
    m.attr("BUDGET_QR") = py::int_(HALA_LINALG_BUDGET_QR);
    m.attr("BUDGET_CHOLESKY") = py::int_(HALA_LINALG_BUDGET_CHOLESKY);
    m.attr("BUDGET_SVD") = py::int_(HALA_LINALG_BUDGET_SVD);
    m.attr("BUDGET_EIG") = py::int_(HALA_LINALG_BUDGET_EIG);
    m.attr("BUDGET_SOLVE") = py::int_(HALA_LINALG_BUDGET_SOLVE);
    m.attr("BUDGET_LSTSQ") = py::int_(HALA_LINALG_BUDGET_LSTSQ);

    // Strategy constants
    m.attr("BUDGET_STRATEGY_AUTO") = py::int_(HALA_LINALG_BUDGET_STRATEGY_AUTO);
    m.attr("BUDGET_STRATEGY_MINIMAL") = py::int_(HALA_LINALG_BUDGET_STRATEGY_MINIMAL);
    m.attr("BUDGET_STRATEGY_OPTIMAL") = py::int_(HALA_LINALG_BUDGET_STRATEGY_OPTIMAL);
    m.attr("BUDGET_STRATEGY_USER") = py::int_(HALA_LINALG_BUDGET_STRATEGY_USER);

    // Version and diagnostics
    m.def("foundation_version", &hala_linalg_foundation_version,
          "Get BLAS/LAPACK backend version");

    m.def("workspace_budget_bytes", &hala_linalg_workspace_budget_bytes,
          py::arg("operation"),
          py::arg("m"),
          py::arg("n"),
          py::arg("nrhs") = 1,
          py::arg("strategy") = HALA_LINALG_BUDGET_STRATEGY_AUTO,
          "Calculate workspace memory budget for operation");

    // Basic operations
    m.def("solve", [](py::array A, py::array b) {
        // Implementation using Array wrapper
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("b"),
       "Solve linear system Ax = b");

    m.def("inv", [](py::array A) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"),
       "Compute matrix inverse");

    m.def("det", [](py::array A) -> double {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"),
       "Compute matrix determinant");

    m.def("norm", [](py::array A, int ord) -> double {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("ord") = 2,
       "Compute matrix or vector norm");

    // Decompositions
    m.def("cholesky", [](py::array A) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"),
       "Cholesky decomposition of positive definite matrix");

    m.def("qr", [](py::array A, bool mode_full) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("mode") = true,
       "QR decomposition");

    m.def("svd", [](py::array A, bool full_matrices, bool compute_uv) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"),
       py::arg("full_matrices") = true,
       py::arg("compute_uv") = true,
       "Singular value decomposition");

    m.def("eig", [](py::array A) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"),
       "Eigenvalue decomposition");

    m.def("eigh", [](py::array A, bool lower) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("lower") = true,
       "Eigenvalue decomposition for Hermitian/symmetric matrices");

    m.def("lstsq", [](py::array A, py::array b, double rcond) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("b"), py::arg("rcond") = -1.0,
       "Least-squares solution to linear system");

    // Matrix operations
    m.def("matmul", [](py::array A, py::array B) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("B"),
       "Matrix multiplication");

    m.def("dot", [](py::array a, py::array b) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("a"), py::arg("b"),
       "Dot product of vectors");

    m.def("outer", [](py::array a, py::array b) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("a"), py::arg("b"),
       "Outer product of vectors");

    m.def("kron", [](py::array A, py::array B) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("B"),
       "Kronecker product");

    // Validation utilities
    m.def("validation_max_abs_diff", [](py::array left, py::array right) -> double {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("left"), py::arg("right"),
       "Maximum absolute difference between arrays");

    m.def("validation_relative_diff", [](py::array left, py::array right) -> double {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("left"), py::arg("right"),
       "Relative difference between arrays");
}

// ══════════════════════════════════════════════════════════════════
//  Sparse Matrix Module
// ══════════════════════════════════════════════════════════════════

void register_sparse_module(py::module_& parent) {
    auto m = parent.def_submodule("sparse", "Sparse matrix operations");

    // Sparse matrix formats
    py::enum_<hala_sparse_format_t>(m, "Format")
        .value("COO", HALA_SPARSE_COO, "Coordinate format")
        .value("CSR", HALA_SPARSE_CSR, "Compressed sparse row")
        .value("CSC", HALA_SPARSE_CSC, "Compressed sparse column")
        .value("BSR", HALA_SPARSE_BSR, "Block sparse row")
        .export_values();

    // Sparse matrix class
    py::class_<hala_sparse_matrix_t>(m, "SparseMatrix")
        .def_readonly("format", &hala_sparse_matrix_t::format)
        .def_readonly("rows", &hala_sparse_matrix_t::rows)
        .def_readonly("cols", &hala_sparse_matrix_t::cols)
        .def_readonly("nnz", &hala_sparse_matrix_t::nnz)
        .def("__repr__", [](const hala_sparse_matrix_t& mat) {
            return "<SparseMatrix " + std::to_string(mat.rows) + "x" +
                   std::to_string(mat.cols) + " nnz=" + std::to_string(mat.nnz) + ">";
        });

    // Sparse operations
    m.def("from_dense", [](py::array dense, double tol) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("dense"), py::arg("tol") = 1e-10,
       "Convert dense matrix to sparse");

    m.def("to_dense", [](const hala_sparse_matrix_t& sparse) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("sparse"),
       "Convert sparse matrix to dense");

    m.def("spmv", [](const hala_sparse_matrix_t& A, py::array x) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("x"),
       "Sparse matrix-vector multiplication");

    m.def("spsolve", [](const hala_sparse_matrix_t& A, py::array b) {
        throw std::runtime_error("Not yet implemented");
    }, py::arg("A"), py::arg("b"),
       "Solve sparse linear system");
}

// ══════════════════════════════════════════════════════════════════
//  ODE Solver Module
// ══════════════════════════════════════════════════════════════════

void register_ode_module(py::module_& parent) {
    auto m = parent.def_submodule("ode", "Ordinary differential equation solvers");

    // ODE solver methods
    py::enum_<hala_ode_method_t>(m, "Method")
        .value("RK45", HALA_ODE_RK45, "Runge-Kutta 4(5)")
        .value("DOPRI5", HALA_ODE_DOPRI5, "Dormand-Prince 5(4)")
        .value("RK23", HALA_ODE_RK23, "Runge-Kutta 2(3)")
        .value("BDF", HALA_ODE_BDF, "Backward differentiation formula")
        .value("ADAMS", HALA_ODE_ADAMS, "Adams-Bashforth-Moulton")
        .export_values();

    // ODE configuration
    py::class_<hala_ode_config_t>(m, "Config")
        .def(py::init<>())
        .def_readwrite("method", &hala_ode_config_t::method)
        .def_readwrite("rtol", &hala_ode_config_t::rtol)
        .def_readwrite("atol", &hala_ode_config_t::atol)
        .def_readwrite("max_steps", &hala_ode_config_t::max_steps)
        .def_readwrite("first_step", &hala_ode_config_t::first_step);

    // ODE result
    py::class_<hala_ode_result_t>(m, "Result")
        .def_readonly("success", &hala_ode_result_t::success)
        .def_readonly("message", &hala_ode_result_t::message)
        .def_readonly("nfev", &hala_ode_result_t::nfev)
        .def_readonly("njev", &hala_ode_result_t::njev);

    // Solve function
    m.def("solve_ivp", [](
        py::function fun,
        std::tuple<double, double> t_span,
        py::array y0,
        py::object method,
        double rtol,
        double atol,
        py::object t_eval
    ) {
        throw std::runtime_error("Not yet implemented");
    },
    py::arg("fun"),
    py::arg("t_span"),
    py::arg("y0"),
    py::arg("method") = "RK45",
    py::arg("rtol") = 1e-3,
    py::arg("atol") = 1e-6,
    py::arg("t_eval") = py::none(),
    R"doc(
    Solve initial value problem for ODE system.

    Parameters
    ----------
    fun : callable
        Right-hand side of the system: dy/dt = fun(t, y)
    t_span : tuple
        Interval of integration (t0, tf)
    y0 : array_like
        Initial state
    method : str, optional
        Integration method
    rtol, atol : float, optional
        Relative and absolute tolerances
    t_eval : array_like, optional
        Times at which to store solution

    Returns
    -------
    result : Result
        Solution object
    )doc");
}

// ══════════════════════════════════════════════════════════════════
//  Optimization Module
// ══════════════════════════════════════════════════════════════════

void register_optim_module(py::module_& parent) {
    auto m = parent.def_submodule("optim", "Optimization algorithms");

    // Optimization methods
    py::enum_<hala_optim_method_t>(m, "Method")
        .value("BFGS", HALA_OPTIM_BFGS, "BFGS quasi-Newton")
        .value("LBFGS", HALA_OPTIM_LBFGS, "Limited-memory BFGS")
        .value("CG", HALA_OPTIM_CG, "Conjugate gradient")
        .value("NELDER_MEAD", HALA_OPTIM_NELDER_MEAD, "Nelder-Mead simplex")
        .value("POWELL", HALA_OPTIM_POWELL, "Powell's method")
        .export_values();

    // Optimization result
    py::class_<hala_optim_result_t>(m, "Result")
        .def_readonly("success", &hala_optim_result_t::success)
        .def_readonly("message", &hala_optim_result_t::message)
        .def_readonly("nfev", &hala_optim_result_t::nfev)
        .def_readonly("njev", &hala_optim_result_t::njev)
        .def_readonly("nit", &hala_optim_result_t::nit)
        .def_readonly("fun", &hala_optim_result_t::fun);

    // Minimize function
    m.def("minimize", [](
        py::function fun,
        py::array x0,
        py::object method,
        py::object jac,
        py::object bounds,
        py::object constraints,
        double tol,
        py::object options
    ) {
        throw std::runtime_error("Not yet implemented");
    },
    py::arg("fun"),
    py::arg("x0"),
    py::arg("method") = py::none(),
    py::arg("jac") = py::none(),
    py::arg("bounds") = py::none(),
    py::arg("constraints") = py::none(),
    py::arg("tol") = py::none(),
    py::arg("options") = py::none(),
    "Minimize scalar function of one or more variables");

    // Root finding
    m.def("root_scalar", [](
        py::function f,
        double a,
        double b,
        py::object method,
        double xtol,
        double rtol,
        int maxiter
    ) {
        throw std::runtime_error("Not yet implemented");
    },
    py::arg("f"),
    py::arg("a") = py::none(),
    py::arg("b") = py::none(),
    py::arg("method") = "brentq",
    py::arg("xtol") = 1e-12,
    py::arg("rtol") = 4.4e-16,
    py::arg("maxiter") = 100,
    "Find root of scalar function");

    m.def("root", [](
        py::function fun,
        py::array x0,
        py::object jac,
        py::object method,
        double tol
    ) {
        throw std::runtime_error("Not yet implemented");
    },
    py::arg("fun"),
    py::arg("x0"),
    py::arg("jac") = py::none(),
    py::arg("method") = "hybr",
    py::arg("tol") = py::none(),
    "Find root of vector function");
}

// ══════════════════════════════════════════════════════════════════
//  Special Functions Module
// ══════════════════════════════════════════════════════════════════

void register_special_module(py::module_& parent) {
    auto m = parent.def_submodule("special", "Special mathematical functions");

    // Gamma functions
    m.def("gamma", &hala_gamma, py::arg("x"),
          "Gamma function");
    m.def("lgamma", &hala_lgamma, py::arg("x"),
          "Natural logarithm of absolute value of gamma function");
    m.def("digamma", &hala_digamma, py::arg("x"),
          "Digamma function (psi function)");
    m.def("beta", &hala_beta, py::arg("a"), py::arg("b"),
          "Beta function");

    // Error functions
    m.def("erf", &hala_erf, py::arg("x"),
          "Error function");
    m.def("erfc", &hala_erfc, py::arg("x"),
          "Complementary error function");
    m.def("erfinv", &hala_erfinv, py::arg("x"),
          "Inverse error function");

    // Bessel functions
    m.def("j0", &hala_j0, py::arg("x"),
          "Bessel function of first kind, order 0");
    m.def("j1", &hala_j1, py::arg("x"),
          "Bessel function of first kind, order 1");
    m.def("jn", &hala_jn, py::arg("n"), py::arg("x"),
          "Bessel function of first kind, order n");
    m.def("y0", &hala_y0, py::arg("x"),
          "Bessel function of second kind, order 0");
    m.def("y1", &hala_y1, py::arg("x"),
          "Bessel function of second kind, order 1");
    m.def("i0", &hala_i0, py::arg("x"),
          "Modified Bessel function of first kind, order 0");

    // Elliptic integrals
    m.def("ellipk", &hala_ellipk, py::arg("m"),
          "Complete elliptic integral of first kind");
    m.def("ellipe", &hala_ellipe, py::arg("m"),
          "Complete elliptic integral of second kind");
}

} // namespace python
} // namespace hala

// Module entry point
PYBIND11_MODULE(_hala_numeric, m) {
    m.doc() = "HaLa Numeric - Advanced numerical algorithms";

    hala::python::register_linalg_module(m);
    hala::python::register_sparse_module(m);
    hala::python::register_ode_module(m);
    hala::python::register_optim_module(m);
    hala::python::register_special_module(m);
}
