//! PyO3 Python bindings for all HaLa Rust crates.
//!
//! This crate produces the `_hala_rust` Python extension module,
//! exposing all Rust-implemented algorithms to Python.

use pyo3::prelude::*;
use pyo3::wrap_pyfunction;
use numpy::{PyArray1, PyArray2, PyReadonlyArray1, PyReadonlyArray2, IntoPyArray};

// ═══════════════════════════════════════════════════════════════
//  Submodule registration
// ═══════════════════════════════════════════════════════════════

mod py_linalg;
mod py_optim;
mod py_stats;
mod py_ml;
mod py_dl;
mod py_signal;
mod py_image;
mod py_graph;
mod py_geometry;
mod py_finance;
mod py_control;
mod py_robotics;
mod py_physics;
mod py_fem;
mod py_simulate;
mod py_comm;
mod py_circuit;
mod py_cv;
mod py_text;
mod py_symbolic;
mod py_ode;
mod py_sparse;
mod py_numeric;
mod py_notebook;

/// The main Python module: `_hala_rust`
#[pymodule]
fn _hala_rust(m: &Bound<'_, PyModule>) -> PyResult<()> {
    // Version info
    m.add("__version__", env!("CARGO_PKG_VERSION"))?;

    // Register submodules
    register_submodule(m, "linalg", py_linalg::register)?;
    register_submodule(m, "optim", py_optim::register)?;
    register_submodule(m, "stats", py_stats::register)?;
    register_submodule(m, "ml", py_ml::register)?;
    register_submodule(m, "dl", py_dl::register)?;
    register_submodule(m, "signal", py_signal::register)?;
    register_submodule(m, "image", py_image::register)?;
    register_submodule(m, "graph", py_graph::register)?;
    register_submodule(m, "geometry", py_geometry::register)?;
    register_submodule(m, "finance", py_finance::register)?;
    register_submodule(m, "control", py_control::register)?;
    register_submodule(m, "robotics", py_robotics::register)?;
    register_submodule(m, "physics", py_physics::register)?;
    register_submodule(m, "fem", py_fem::register)?;
    register_submodule(m, "simulate", py_simulate::register)?;
    register_submodule(m, "comm", py_comm::register)?;
    register_submodule(m, "circuit", py_circuit::register)?;
    register_submodule(m, "cv", py_cv::register)?;
    register_submodule(m, "text", py_text::register)?;
    register_submodule(m, "symbolic", py_symbolic::register)?;
    register_submodule(m, "ode", py_ode::register)?;
    register_submodule(m, "sparse", py_sparse::register)?;
    register_submodule(m, "numeric", py_numeric::register)?;
    register_submodule(m, "notebook", py_notebook::register)?;

    Ok(())
}

/// Helper to register a submodule.
fn register_submodule(
    parent: &Bound<'_, PyModule>,
    name: &str,
    register_fn: fn(&Bound<'_, PyModule>) -> PyResult<()>,
) -> PyResult<()> {
    let py = parent.py();
    let sub = PyModule::new(py, name)?;
    register_fn(&sub)?;
    parent.add_submodule(&sub)?;

    // Make submodule importable as _hala_rust.{name}
    py.import("sys")?
        .getattr("modules")?
        .set_item(format!("_hala_rust.{}", name), &sub)?;

    Ok(())
}
