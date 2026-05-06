//! HaLa Notebook official frozen assets and optional `.ipynb` bridge.
//!
//! The primary frozen assets are exposed from `foundation` as the workspace
//! session result object pack, execution recovery cache pack, regression
//! sample packs, desktop workspace entry, and standalone shell workspace
//! bridges for desktop integration.
//! Frozen bundle, manifest, and workspace bundle accessors are re-exported
//! from `bundle` for archive and shell-bridge consumption.
//!
//! The `Notebook` model below remains available only for `.ipynb` migration
//! and acceptance bridging, not as the primary frozen asset path.

mod bundle;
mod foundation;

pub use bundle::*;
pub use foundation::*;

use serde::{Deserialize, Serialize};
use std::fs;
use std::io;
use std::path::Path;

// ── Core types ───────────────────────────────────────────────────

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct Notebook {
    pub metadata: NotebookMetadata,
    pub cells: Vec<Cell>,
    pub nbformat: u32,
    pub nbformat_minor: u32,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct NotebookMetadata {
    pub name: String,
    pub kernel: KernelSpec,
    pub language_info: LanguageInfo,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct KernelSpec {
    pub name: String,
    pub display_name: String,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct LanguageInfo {
    pub name: String,
    pub version: String,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "cell_type")]
pub enum Cell {
    #[serde(rename = "code")]
    Code(CodeCell),
    #[serde(rename = "markdown")]
    Markdown(MarkdownCell),
    #[serde(rename = "raw")]
    Raw(RawCell),
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct CodeCell {
    pub source: Vec<String>,
    pub outputs: Vec<Output>,
    pub execution_count: Option<u64>,
    pub metadata: CellMetadata,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct MarkdownCell {
    pub source: Vec<String>,
    pub metadata: CellMetadata,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct RawCell {
    pub source: Vec<String>,
    pub metadata: CellMetadata,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct CellMetadata {
    #[serde(default)]
    pub collapsed: bool,
    #[serde(default)]
    pub scrolled: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "output_type")]
pub enum Output {
    #[serde(rename = "stream")]
    Stream { name: String, text: Vec<String> },
    #[serde(rename = "execute_result")]
    ExecuteResult {
        execution_count: u64,
        data: OutputData,
        metadata: serde_json::Value,
    },
    #[serde(rename = "error")]
    Error {
        ename: String,
        evalue: String,
        traceback: Vec<String>,
    },
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct OutputData {
    #[serde(
        rename = "text/plain",
        default,
        skip_serializing_if = "Option::is_none"
    )]
    pub text_plain: Option<Vec<String>>,
    #[serde(rename = "text/html", default, skip_serializing_if = "Option::is_none")]
    pub text_html: Option<Vec<String>>,
    #[serde(rename = "image/png", default, skip_serializing_if = "Option::is_none")]
    pub image_png: Option<String>,
}

// ── Constructors ─────────────────────────────────────────────────

impl Notebook {
    pub fn new(name: &str) -> Self {
        Self {
            metadata: NotebookMetadata {
                name: name.to_string(),
                kernel: KernelSpec {
                    name: "hala".to_string(),
                    display_name: "HaLa".to_string(),
                },
                language_info: LanguageInfo {
                    name: "python".to_string(),
                    version: "3.11".to_string(),
                },
            },
            cells: Vec::new(),
            nbformat: 4,
            nbformat_minor: 5,
        }
    }

    pub fn add_code_cell(&mut self, source: &str) {
        let lines = split_source(source);
        self.cells.push(Cell::Code(CodeCell {
            source: lines,
            outputs: Vec::new(),
            execution_count: None,
            metadata: CellMetadata::default(),
        }));
    }

    pub fn add_markdown_cell(&mut self, source: &str) {
        let lines = split_source(source);
        self.cells.push(Cell::Markdown(MarkdownCell {
            source: lines,
            metadata: CellMetadata::default(),
        }));
    }

    pub fn add_raw_cell(&mut self, source: &str) {
        let lines = split_source(source);
        self.cells.push(Cell::Raw(RawCell {
            source: lines,
            metadata: CellMetadata::default(),
        }));
    }

    pub fn cell_count(&self) -> usize {
        self.cells.len()
    }

    pub fn code_cells(&self) -> Vec<&CodeCell> {
        self.cells
            .iter()
            .filter_map(|c| match c {
                Cell::Code(cc) => Some(cc),
                _ => None,
            })
            .collect()
    }

    pub fn markdown_cells(&self) -> Vec<&MarkdownCell> {
        self.cells
            .iter()
            .filter_map(|c| match c {
                Cell::Markdown(mc) => Some(mc),
                _ => None,
            })
            .collect()
    }

    /// Set execution result for a code cell.
    pub fn set_output(&mut self, cell_idx: usize, output: Output) {
        if let Some(Cell::Code(ref mut cc)) = self.cells.get_mut(cell_idx) {
            cc.outputs.push(output);
        }
    }

    /// Set execution count for a code cell.
    pub fn set_execution_count(&mut self, cell_idx: usize, count: u64) {
        if let Some(Cell::Code(ref mut cc)) = self.cells.get_mut(cell_idx) {
            cc.execution_count = Some(count);
        }
    }
}

// ── Serialization ────────────────────────────────────────────────

pub fn to_json(nb: &Notebook) -> Result<String, serde_json::Error> {
    serde_json::to_string_pretty(nb)
}

pub fn from_json(json: &str) -> Result<Notebook, serde_json::Error> {
    serde_json::from_str(json)
}

pub fn to_json_compact(nb: &Notebook) -> Result<String, serde_json::Error> {
    serde_json::to_string(nb)
}

pub fn save_ipynb_file<P>(nb: &Notebook, path: P) -> io::Result<()>
where
    P: AsRef<Path>,
{
    let json = to_json(nb).map_err(|error| io::Error::new(io::ErrorKind::InvalidData, error))?;
    fs::write(path, json)
}

pub fn load_ipynb_file<P>(path: P) -> io::Result<Notebook>
where
    P: AsRef<Path>,
{
    let json = fs::read_to_string(path)?;
    from_json(&json).map_err(|error| io::Error::new(io::ErrorKind::InvalidData, error))
}

// ── Helpers ──────────────────────────────────────────────────────

fn split_source(source: &str) -> Vec<String> {
    let mut lines: Vec<String> = source.lines().map(|l| format!("{l}\n")).collect();
    // Last line should not have trailing newline if source doesn't end with one
    if !source.ends_with('\n') {
        if let Some(last) = lines.last_mut() {
            *last = last.trim_end_matches('\n').to_string();
        }
    }
    if lines.is_empty() {
        lines.push(String::new());
    }
    lines
}

// ── Tests ────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;
    use std::time::{SystemTime, UNIX_EPOCH};

    #[test]
    fn test_new_notebook() {
        let nb = Notebook::new("test");
        assert_eq!(nb.metadata.name, "test");
        assert_eq!(nb.nbformat, 4);
        assert_eq!(nb.cells.len(), 0);
    }

    #[test]
    fn test_add_cells() {
        let mut nb = Notebook::new("demo");
        nb.add_code_cell("print('hello')");
        nb.add_markdown_cell("# Title");
        nb.add_raw_cell("raw text");
        assert_eq!(nb.cell_count(), 3);
        assert_eq!(nb.code_cells().len(), 1);
        assert_eq!(nb.markdown_cells().len(), 1);
    }

    #[test]
    fn test_roundtrip_json() {
        let mut nb = Notebook::new("roundtrip");
        nb.add_code_cell("x = 1 + 2\nprint(x)");
        nb.add_markdown_cell("## Section\nSome text.");

        let json = to_json(&nb).unwrap();
        let nb2 = from_json(&json).unwrap();
        assert_eq!(nb, nb2);
    }

    #[test]
    fn test_set_output() {
        let mut nb = Notebook::new("output");
        nb.add_code_cell("1 + 1");
        nb.set_execution_count(0, 1);
        nb.set_output(
            0,
            Output::Stream {
                name: "stdout".to_string(),
                text: vec!["2\n".to_string()],
            },
        );

        let cells = nb.code_cells();
        assert_eq!(cells[0].execution_count, Some(1));
        assert_eq!(cells[0].outputs.len(), 1);
    }

    #[test]
    fn test_split_source() {
        let lines = split_source("a\nb\nc");
        assert_eq!(lines, vec!["a\n", "b\n", "c"]);

        let lines2 = split_source("single");
        assert_eq!(lines2, vec!["single"]);
    }

    #[test]
    fn test_save_and_load_ipynb_file_roundtrip() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let path = std::env::temp_dir().join(format!("hala-notebook-bridge-{unique}.ipynb"));

        let mut nb = Notebook::new("file-roundtrip");
        nb.add_markdown_cell("# Frozen Notebook Bridge");
        nb.add_code_cell("x = 1\nx");
        nb.set_execution_count(1, 1);
        nb.set_output(
            1,
            Output::ExecuteResult {
                execution_count: 1,
                data: OutputData {
                    text_plain: Some(vec!["1".to_string()]),
                    text_html: None,
                    image_png: None,
                },
                metadata: serde_json::Value::Null,
            },
        );

        save_ipynb_file(&nb, &path).unwrap();
        let loaded = load_ipynb_file(&path).unwrap();

        assert_eq!(loaded, nb);

        let _ = fs::remove_file(path);
    }

    #[test]
    fn test_load_ipynb_file_rejects_invalid_json() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let path = std::env::temp_dir().join(format!("hala-notebook-invalid-{unique}.ipynb"));

        fs::write(&path, "{ invalid notebook json").unwrap();
        let error = load_ipynb_file(&path).unwrap_err();

        assert_eq!(error.kind(), io::ErrorKind::InvalidData);

        let _ = fs::remove_file(path);
    }
}
