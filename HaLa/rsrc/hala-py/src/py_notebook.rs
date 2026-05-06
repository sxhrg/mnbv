//! Python bindings for hala-notebook.

use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_function(wrap_pyfunction!(create_notebook, m)?)?;
    m.add_function(wrap_pyfunction!(notebook_to_json, m)?)?;
    m.add_function(wrap_pyfunction!(notebook_add_code_cell, m)?)?;
    m.add_function(wrap_pyfunction!(notebook_add_markdown_cell, m)?)?;
    Ok(())
}

#[pyfunction]
fn create_notebook(name: &str) -> PyResult<String> {
    let nb = hala_notebook::Notebook::new(name);
    let json = hala_notebook::to_json(&nb)
        .map_err(|e| pyo3::exceptions::PyRuntimeError::new_err(e.to_string()))?;
    Ok(json)
}

#[pyfunction]
fn notebook_to_json(notebook_json: &str) -> PyResult<String> {
    let nb: hala_notebook::Notebook = hala_notebook::from_json(notebook_json)
        .map_err(|e| pyo3::exceptions::PyRuntimeError::new_err(e.to_string()))?;
    let json = hala_notebook::to_json(&nb)
        .map_err(|e| pyo3::exceptions::PyRuntimeError::new_err(e.to_string()))?;
    Ok(json)
}

#[pyfunction]
fn notebook_add_code_cell(notebook_json: &str, source: &str) -> PyResult<String> {
    let mut nb: hala_notebook::Notebook = hala_notebook::from_json(notebook_json)
        .map_err(|e| pyo3::exceptions::PyRuntimeError::new_err(e.to_string()))?;
    nb.add_code_cell(source);
    let json = hala_notebook::to_json(&nb)
        .map_err(|e| pyo3::exceptions::PyRuntimeError::new_err(e.to_string()))?;
    Ok(json)
}

#[pyfunction]
fn notebook_add_markdown_cell(notebook_json: &str, source: &str) -> PyResult<String> {
    let mut nb: hala_notebook::Notebook = hala_notebook::from_json(notebook_json)
        .map_err(|e| pyo3::exceptions::PyRuntimeError::new_err(e.to_string()))?;
    nb.add_markdown_cell(source);
    let json = hala_notebook::to_json(&nb)
        .map_err(|e| pyo3::exceptions::PyRuntimeError::new_err(e.to_string()))?;
    Ok(json)
}
