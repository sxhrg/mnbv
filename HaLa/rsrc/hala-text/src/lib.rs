//! HaLa Text — NLP utilities: tokenization, similarity, TF-IDF, edit distance

use std::collections::{HashMap, HashSet};
use std::sync::OnceLock;

pub fn tokenize(text: &str) -> Vec<String> {
    text.split(|c: char| c.is_whitespace() || ",.;:!?\"'()[]{}".contains(c))
        .filter(|s| !s.is_empty())
        .map(|s| s.to_string())
        .collect()
}

pub fn tokenize_lower(text: &str) -> Vec<String> {
    tokenize(text)
        .into_iter()
        .map(|s| s.to_lowercase())
        .collect()
}

pub fn ngrams(tokens: &[String], n: usize) -> Vec<Vec<String>> {
    if tokens.len() < n {
        return Vec::new();
    }
    (0..=tokens.len() - n)
        .map(|i| tokens[i..i + n].to_vec())
        .collect()
}

pub fn char_ngrams(text: &str, n: usize) -> Vec<String> {
    let chars: Vec<char> = text.chars().collect();
    if chars.len() < n {
        return Vec::new();
    }
    (0..=chars.len() - n)
        .map(|i| chars[i..i + n].iter().collect())
        .collect()
}

pub fn edit_distance(a: &str, b: &str) -> usize {
    let a: Vec<char> = a.chars().collect();
    let b: Vec<char> = b.chars().collect();
    let (m, n) = (a.len(), b.len());
    let mut dp = vec![vec![0usize; n + 1]; m + 1];
    for i in 0..=m {
        dp[i][0] = i;
    }
    for j in 0..=n {
        dp[0][j] = j;
    }
    for i in 1..=m {
        for j in 1..=n {
            let cost = if a[i - 1] == b[j - 1] { 0 } else { 1 };
            dp[i][j] = (dp[i - 1][j] + 1)
                .min(dp[i][j - 1] + 1)
                .min(dp[i - 1][j - 1] + cost);
        }
    }
    dp[m][n]
}

pub fn lcs(a: &str, b: &str) -> String {
    let a: Vec<char> = a.chars().collect();
    let b: Vec<char> = b.chars().collect();
    let (m, n) = (a.len(), b.len());
    let mut dp = vec![vec![0usize; n + 1]; m + 1];
    for i in 1..=m {
        for j in 1..=n {
            dp[i][j] = if a[i - 1] == b[j - 1] {
                dp[i - 1][j - 1] + 1
            } else {
                dp[i - 1][j].max(dp[i][j - 1])
            };
        }
    }
    let mut result = Vec::new();
    let (mut i, mut j) = (m, n);
    while i > 0 && j > 0 {
        if a[i - 1] == b[j - 1] {
            result.push(a[i - 1]);
            i -= 1;
            j -= 1;
        } else if dp[i - 1][j] >= dp[i][j - 1] {
            i -= 1;
        } else {
            j -= 1;
        }
    }
    result.reverse();
    result.into_iter().collect()
}

pub fn cosine_similarity(a: &[f64], b: &[f64]) -> f64 {
    let dot: f64 = a.iter().zip(b.iter()).map(|(x, y)| x * y).sum();
    let na = a.iter().map(|x| x * x).sum::<f64>().sqrt();
    let nb = b.iter().map(|x| x * x).sum::<f64>().sqrt();
    if na < 1e-15 || nb < 1e-15 {
        0.0
    } else {
        dot / (na * nb)
    }
}

pub fn jaccard_similarity(a: &[String], b: &[String]) -> f64 {
    let sa: std::collections::HashSet<_> = a.iter().collect();
    let sb: std::collections::HashSet<_> = b.iter().collect();
    let inter = sa.intersection(&sb).count();
    let union = sa.union(&sb).count();
    if union == 0 {
        0.0
    } else {
        inter as f64 / union as f64
    }
}

pub fn word_frequency(tokens: &[String]) -> HashMap<String, usize> {
    let mut freq = HashMap::new();
    for t in tokens {
        *freq.entry(t.clone()).or_insert(0) += 1;
    }
    freq
}

pub fn tfidf(documents: &[Vec<String>]) -> (Vec<Vec<f64>>, Vec<String>) {
    let mut vocab: HashMap<String, usize> = HashMap::new();
    let mut words = Vec::new();
    for doc in documents {
        for word in doc {
            if !vocab.contains_key(word) {
                vocab.insert(word.clone(), words.len());
                words.push(word.clone());
            }
        }
    }
    let n_docs = documents.len() as f64;
    let nv = words.len();
    let mut df = vec![0.0; nv];
    for doc in documents {
        let unique: std::collections::HashSet<_> = doc.iter().collect();
        for word in unique {
            if let Some(&idx) = vocab.get(word) {
                df[idx] += 1.0;
            }
        }
    }
    let idf: Vec<f64> = df
        .iter()
        .map(|&d| (n_docs / (1.0 + d)).ln() + 1.0)
        .collect();
    let matrix: Vec<Vec<f64>> = documents
        .iter()
        .map(|doc| {
            let mut tf = vec![0.0; nv];
            for word in doc {
                if let Some(&idx) = vocab.get(word) {
                    tf[idx] += 1.0;
                }
            }
            let dl = doc.len().max(1) as f64;
            tf.iter()
                .zip(idf.iter())
                .map(|(&t, &i)| (t / dl) * i)
                .collect()
        })
        .collect();
    (matrix, words)
}

pub fn bm25(documents: &[Vec<String>], query: &[String], k1: f64, b: f64) -> Vec<f64> {
    let n = documents.len() as f64;
    let avg_dl: f64 = documents.iter().map(|d| d.len() as f64).sum::<f64>() / n;
    let mut df: HashMap<String, f64> = HashMap::new();
    for doc in documents {
        let unique: std::collections::HashSet<_> = doc.iter().collect();
        for word in unique {
            *df.entry(word.clone()).or_insert(0.0) += 1.0;
        }
    }
    documents
        .iter()
        .map(|doc| {
            let dl = doc.len() as f64;
            let mut tf: HashMap<&String, f64> = HashMap::new();
            for word in doc {
                *tf.entry(word).or_insert(0.0) += 1.0;
            }
            query
                .iter()
                .map(|q| {
                    let f = tf.get(q).copied().unwrap_or(0.0);
                    let d = df.get(q).copied().unwrap_or(0.0);
                    let idf = ((n - d + 0.5) / (d + 0.5) + 1.0).ln();
                    idf * (f * (k1 + 1.0)) / (f + k1 * (1.0 - b + b * dl / avg_dl))
                })
                .sum()
        })
        .collect()
}

pub fn rouge_n(reference: &[String], hypothesis: &[String], n: usize) -> f64 {
    let ref_ngrams: Vec<Vec<String>> = ngrams(reference, n);
    let hyp_ngrams: Vec<Vec<String>> = ngrams(hypothesis, n);
    if ref_ngrams.is_empty() {
        return 0.0;
    }
    let matches = hyp_ngrams.iter().filter(|h| ref_ngrams.contains(h)).count();
    matches as f64 / ref_ngrams.len() as f64
}

pub const HALA_TEXT_OBJECT_SCHEMA_VERSION: u32 = 1;
pub const HALA_TEXT_OBJECT_VERSION_TAG: &str = "text.foundation.v1";
pub const HALA_TEXT_FOUNDATION_PACKET: &str = "P1-TEXT-FOUNDATION-001";

pub const HALA_TEXT_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];

pub const HALA_TEXT_PUBLIC_CAPABILITIES: [&str; 13] = [
    "text_intake_report",
    "encoding_probe",
    "encoding_normalization",
    "encoding_detection_and_repair",
    "text_cleaning_and_utf8_normalization",
    "corpus_metadata_backbone",
    "text_corpus_catalog",
    "literature_parsing_task_sheet",
    "term_alias_glossary",
    "entity_relation_sample_set",
    "text_acceptance_evaluation",
    "workspace_entry",
    "txt_csv_jsonl_formal_interop",
];

pub const HALA_TEXT_INTERNAL_VALIDATION_CAPABILITIES: [&str; 14] = [
    "pdf_bridge_import",
    "epub_bridge_import",
    "office_bridge_import",
    "pdf_epub_office_bridge_import",
    "tei_structure_probe",
    "jats_structure_probe",
    "rule_lexical_analysis",
    "subword_tokenization_and_benchmarking",
    "entity_relation_seeding",
    "inverted_index_and_bm25_alignment",
    "avx2_byte_clean_lane",
    "avx512_vector_match_lane",
    "gpu_encoder_retrieval_lane",
    "external_bridge_exit_plan",
];

pub const HALA_TEXT_FROZEN_OBJECTS: [&str; 5] = [
    "text_intake_report",
    "text_corpus_catalog",
    "literature_parsing_task_sheet",
    "term_alias_glossary",
    "entity_relation_sample_set",
];

pub const HALA_TEXT_PACKET_ACCEPTANCE_CASE_IDS: [&str; 4] = [
    "txt_research_review_utf8",
    "txt_research_review_latin1",
    "csv_enterprise_knowledge_cp1252_rows",
    "jsonl_paper_sections_utf16_stream",
];

pub const HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_CASE_IDS: [&str; 4] = [
    "csv_enterprise_knowledge_rows",
    "jsonl_paper_sections_stream",
    "xml_jats_metadata_probe",
    "xml_tei_metadata_probe",
];

pub const HALA_TEXT_PACKET_ACCEPTANCE_GATE_IDS: [&str; 9] = [
    "gate.text.public_case_pass_ratio",
    "gate.text.public_encoding_variants",
    "gate.text.decoded_character_ratio",
    "gate.text.control_code_residue",
    "gate.text.term_fields",
    "gate.text.relation_fields",
    "gate.text.task_sheet_fields",
    "gate.text.bytes_per_character",
    "gate.text.metadata_overhead",
];

pub const HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_GATE_IDS: [&str; 1] =
    ["gate.text.lexical_trace_fields"];

pub const HALA_TEXT_HARDWARE_EVALUATION_LANES: [&str; 3] = [
    "avx2_byte_clean_lane",
    "avx512_vector_match_lane",
    "gpu_encoder_retrieval_lane",
];

pub const HALA_TEXT_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "task_scheduler",
];

pub const HALA_TEXT_REFERENCE_PROFILES: [&str; 3] = [
    "huggingface_workflow_reference",
    "grobid_object_model_baseline",
    "elasticsearch_interop_threshold",
];

pub const HALA_TEXT_ASSET_PATHS: [&str; 14] = [
    "rsrc/hala-text/assets/text_foundation_freeze.json",
    "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
    "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
    "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
    "rsrc/hala-text/assets/entity_relation_samples.jsonl",
    "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
    "rsrc/hala-text/corpora/research_review_utf8.txt",
    "rsrc/hala-text/corpora/research_review_latin1.txt",
    "rsrc/hala-text/corpora/enterprise_kb.csv",
    "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
    "rsrc/hala-text/corpora/paper_sections.jsonl",
    "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
    "rsrc/hala-text/corpora/jats_metadata.xml",
    "rsrc/hala-text/corpora/tei_metadata.tei.xml",
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaTextStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaTextCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaTextGateDimension {
    ParsingCorrectness,
    RetrievalAndExtraction,
    ThroughputAndMemory,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaTextCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub schema_version: u32,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextObjectSemanticContract {
    pub object_id: &'static str,
    pub record_kind: &'static str,
    pub asset_path: &'static str,
    pub primary_key: &'static str,
    pub field_names: &'static [&'static str],
    pub integration_fields: &'static [&'static str],
    pub trace_fields: &'static [&'static str],
    pub notes: &'static str,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: HalaTextCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextAcceptanceCase {
    pub case_id: &'static str,
    pub stage: HalaTextStage,
    pub scenario: &'static str,
    pub format_kind: &'static str,
    pub asset_path: &'static str,
    pub expected_encoding: &'static str,
    pub expected_record_count: usize,
    pub min_character_count: usize,
    pub min_record_count: usize,
    pub workflow_lanes: &'static [&'static str],
    pub public: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaTextAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaTextGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaTextCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextRuntimeBinding {
    pub binding_id: &'static str,
    pub shared_layer: &'static str,
    pub target: &'static str,
    pub status: &'static str,
    pub diagnostic_label: &'static str,
    pub notes: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextWorkflowService {
    pub workflow_id: &'static str,
    pub status: &'static str,
    pub entrypoints: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextFoundationAlignmentEntry {
    pub alignment_id: &'static str,
    pub summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaTextAcceptanceThresholdEntry {
    pub profile_id: &'static str,
    pub metric_id: &'static str,
    pub value_type: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub values: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextBridgePolicyEntry {
    pub policy_id: &'static str,
    pub statement: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextCapabilityCommitment {
    pub capability_id: &'static str,
    pub display_name: &'static str,
    pub commitment: HalaTextCommitmentLevel,
    pub stage: HalaTextStage,
    pub workflow_lanes: &'static [&'static str],
    pub formal_objects: &'static [&'static str],
    pub acceptance_gate_ids: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub promotion_target: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextPromotionMilestone {
    pub milestone_id: &'static str,
    pub capability_id: &'static str,
    pub current_stage: HalaTextStage,
    pub target_stage: HalaTextStage,
    pub owner_workflows: &'static [&'static str],
    pub required_gate_ids: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
    pub exit_criteria: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextExternalBridgePlan {
    pub bridge_id: &'static str,
    pub source_family: &'static str,
    pub target_objects: &'static [&'static str],
    pub workflow_lanes: &'static [&'static str],
    pub commitment: HalaTextCommitmentLevel,
    pub scope: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
    pub fallback_path: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextFormalAssetReturnPath {
    pub asset_id: &'static str,
    pub return_target: &'static str,
    pub source_workflows: &'static [&'static str],
    pub required_stage: HalaTextStage,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextDependencyAlignment {
    pub relation_id: &'static str,
    pub target_id: &'static str,
    pub target_label: &'static str,
    pub target_type: &'static str,
    pub relation_kind: &'static str,
    pub status: &'static str,
    pub contract_summary: &'static str,
    pub evidence_assets: &'static [&'static str],
    pub notes: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextDocumentationAsset {
    pub document_id: &'static str,
    pub title: &'static str,
    pub asset_path: &'static str,
    pub coverage_tags: &'static [&'static str],
    pub primary_audience: &'static str,
    pub status: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextStageChecklistItem {
    pub checklist_id: &'static str,
    pub area: &'static str,
    pub objective: &'static str,
    pub deliverables: &'static [&'static str],
    pub completion_signal: &'static str,
    pub status: &'static str,
    pub owner_workflows: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaTextDiagnosticSeverity {
    Info,
    Warning,
    Error,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaTextLexicalTokenKind {
    Word,
    Number,
    Punctuation,
    Symbol,
    Separator,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextVersionTraceEntry {
    pub version: &'static str,
    pub stage: HalaTextStage,
    pub change: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextDiagnosticContextEntry {
    pub key: &'static str,
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextDiagnosticRecord {
    pub code: &'static str,
    pub severity: HalaTextDiagnosticSeverity,
    pub message: &'static str,
    pub context: &'static [HalaTextDiagnosticContextEntry],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextLexicalToken {
    pub ordinal: u32,
    pub kind: HalaTextLexicalTokenKind,
    pub byte_offset: u64,
    pub byte_length: u64,
    pub line: u64,
    pub column: u64,
    pub rule_id: &'static str,
    pub surface: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaTextLexicalTraceSampleEntry {
    pub trace_id: &'static str,
    pub document_id: &'static str,
    pub asset_path: &'static str,
    pub scenario: &'static str,
    pub workflow_lane: &'static str,
    pub benchmark_label: &'static str,
    pub promotion_target: &'static str,
    pub rules_seen: &'static [&'static str],
    pub tokens: &'static [HalaTextLexicalToken],
    pub token_preview_count: usize,
    pub token_count: usize,
    pub word_count: usize,
    pub number_count: usize,
    pub punctuation_count: usize,
    pub symbol_count: usize,
    pub separator_count: usize,
    pub line_count: usize,
    pub max_token_bytes: usize,
    pub status: &'static str,
    pub version_tag: &'static str,
    pub version_trace: &'static [HalaTextVersionTraceEntry],
    pub diagnostics: &'static [HalaTextDiagnosticRecord],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextRuntimeVersionTraceEntry {
    pub version: String,
    pub stage: HalaTextStage,
    pub change: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextRuntimeDiagnosticContextEntry {
    pub key: String,
    pub value: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextRuntimeDiagnosticRecord {
    pub code: String,
    pub severity: HalaTextDiagnosticSeverity,
    pub message: String,
    pub context: Vec<HalaTextRuntimeDiagnosticContextEntry>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaTextAcceptanceCaseReport {
    pub case_id: String,
    pub asset_path: String,
    pub format_kind: String,
    pub expected_encoding: String,
    pub observed_encoding: String,
    pub expected_record_count: usize,
    pub observed_record_count: usize,
    pub character_count: usize,
    pub replacement_character_count: usize,
    pub control_code_residue: usize,
    pub normalized_bytes: usize,
    pub bytes_per_character: f64,
    pub metadata_overhead_ratio: f64,
    pub passed: bool,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaTextAcceptanceGateReport {
    pub gate_id: String,
    pub metric_id: String,
    pub comparator: String,
    pub threshold: f64,
    pub actual: f64,
    pub unit: String,
    pub passed: bool,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaTextAcceptanceSuiteEvaluation {
    pub public_only: bool,
    pub case_reports: Vec<HalaTextAcceptanceCaseReport>,
    pub gate_reports: Vec<HalaTextAcceptanceGateReport>,
    pub failing_gate_ids: Vec<String>,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextCorpusCatalogEntry {
    pub corpus_id: String,
    pub display_name: String,
    pub asset_path: String,
    pub format_kind: String,
    pub encoding: String,
    pub commitment: HalaTextCommitmentLevel,
    pub language_hint: String,
    pub scenario: String,
    pub source_type: String,
    pub workspace_object_kind: String,
    pub workflow_id: String,
    pub acceptance_case_id: String,
    pub project_space_family: String,
    pub workflow_lanes: Vec<String>,
    pub acceptance_case_ids: Vec<String>,
    pub metadata_fields: Vec<String>,
    pub status: String,
    pub integration_targets: Vec<String>,
    pub workspace_views: Vec<String>,
    pub reuse_targets: Vec<String>,
    pub comparison_group: String,
    pub archive_policy: String,
    pub version_tag: String,
    pub version_trace: Vec<HalaTextRuntimeVersionTraceEntry>,
    pub version_trace_count: usize,
    pub diagnostic_trace_count: usize,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
    pub raw_json: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextLiteratureParsingTask {
    pub task_id: String,
    pub title: String,
    pub scenario: String,
    pub primary_role: String,
    pub input_object: String,
    pub output_object: String,
    pub workflow_id: String,
    pub acceptance_case_id: String,
    pub asset_path: String,
    pub workspace_object_kind: String,
    pub commitment: HalaTextCommitmentLevel,
    pub input_corpus_ids: Vec<String>,
    pub required_outputs: Vec<String>,
    pub workflow_lanes: Vec<String>,
    pub scheduler_lane: String,
    pub downstream_workflows: Vec<String>,
    pub template_ids: Vec<String>,
    pub required_bridge_ids: Vec<String>,
    pub acceptance_case_ids: Vec<String>,
    pub status: String,
    pub version_tag: String,
    pub version_trace: Vec<HalaTextRuntimeVersionTraceEntry>,
    pub version_trace_count: usize,
    pub diagnostic_trace_count: usize,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
    pub raw_json: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextTermAliasRecord {
    pub term_id: String,
    pub canonical_name: String,
    pub primary_alias: String,
    pub domain: String,
    pub definition: String,
    pub aliases_json: String,
    pub alias_descriptors_json: String,
    pub workspace_object_kind: String,
    pub provenance: String,
    pub asset_path: String,
    pub revision: String,
    pub owner_workflows: Vec<String>,
    pub lineage_tags: Vec<String>,
    pub diagnostic_labels: Vec<String>,
    pub metadata_json: String,
    pub status: String,
    pub alias_count: usize,
    pub version_tag: String,
    pub version_trace: Vec<HalaTextRuntimeVersionTraceEntry>,
    pub version_trace_count: usize,
    pub diagnostic_trace_count: usize,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
    pub raw_json: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextEntityRelationSample {
    pub sample_id: String,
    pub scenario: String,
    pub source_corpus_id: String,
    pub text: String,
    pub head_term_id: String,
    pub tail_term_id: String,
    pub relation_type: String,
    pub evidence_text: String,
    pub asset_path: String,
    pub workspace_object_kind: String,
    pub consumer_workflows: Vec<String>,
    pub entities_json: String,
    pub relations_json: String,
    pub entity_ids: Vec<String>,
    pub relation_ids: Vec<String>,
    pub entity_count: usize,
    pub relation_count: usize,
    pub version_tag: String,
    pub version_trace: Vec<HalaTextRuntimeVersionTraceEntry>,
    pub version_trace_count: usize,
    pub diagnostic_trace_count: usize,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
    pub raw_json: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextRuntimeLexicalToken {
    pub ordinal: u32,
    pub kind: HalaTextLexicalTokenKind,
    pub byte_offset: u64,
    pub byte_length: u64,
    pub line: u64,
    pub column: u64,
    pub rule_id: String,
    pub surface: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextLexicalTrace {
    pub trace_id: String,
    pub document_id: String,
    pub asset_path: String,
    pub scenario: String,
    pub workflow_lane: String,
    pub benchmark_label: String,
    pub promotion_target: String,
    pub rules_seen: Vec<String>,
    pub tokens: Vec<HalaTextRuntimeLexicalToken>,
    pub token_count: usize,
    pub word_count: usize,
    pub number_count: usize,
    pub punctuation_count: usize,
    pub symbol_count: usize,
    pub separator_count: usize,
    pub line_count: usize,
    pub max_token_bytes: usize,
    pub status: String,
    pub version_tag: String,
    pub version_trace: Vec<HalaTextRuntimeVersionTraceEntry>,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaTextSubwordPieceKind {
    Whole,
    Prefix,
    Infix,
    Suffix,
    Number,
    Fallback,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaTextRuntimeSubwordPiece {
    pub ordinal: u32,
    pub lexical_ordinal: u32,
    pub kind: HalaTextSubwordPieceKind,
    pub byte_offset: u64,
    pub byte_length: u64,
    pub rule_id: String,
    pub surface: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaTextSubwordTokenization {
    pub benchmark_id: String,
    pub document_id: String,
    pub workflow_lane: String,
    pub benchmark_label: String,
    pub promotion_target: String,
    pub vocabulary_source: String,
    pub rules_seen: Vec<String>,
    pub pieces: Vec<HalaTextRuntimeSubwordPiece>,
    pub vocabulary_size: usize,
    pub lexical_token_count: usize,
    pub eligible_token_count: usize,
    pub whole_token_count: usize,
    pub split_token_count: usize,
    pub fallback_token_count: usize,
    pub subword_count: usize,
    pub max_subword_bytes: usize,
    pub mean_subwords_per_token: f64,
    pub coverage_ratio: f64,
    pub version_tag: String,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaTextFoundationPacket {
    pub packet: &'static str,
    pub stage: HalaTextStage,
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub packet_acceptance_case_ids: &'static [&'static str],
    pub supplemental_acceptance_case_ids: &'static [&'static str],
    pub packet_acceptance_gate_ids: &'static [&'static str],
    pub supplemental_acceptance_gate_ids: &'static [&'static str],
    pub packet_lexical_trace_ids: &'static [&'static str],
    pub supplemental_lexical_trace_ids: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
    pub workflow_services: &'static [HalaTextWorkflowService],
    pub shared_foundation_entries: &'static [HalaTextFoundationAlignmentEntry],
    pub acceptance_threshold_entries: &'static [HalaTextAcceptanceThresholdEntry],
    pub external_bridge_policy_entries: &'static [HalaTextBridgePolicyEntry],
    pub formal_objects: &'static [HalaTextFormalObject],
    pub object_semantic_contracts: &'static [HalaTextObjectSemanticContract],
    pub workflows: &'static [HalaTextWorkflowContract],
    pub acceptance_gates: &'static [HalaTextAcceptanceGate],
    pub template_assets: &'static [HalaTextTemplateAsset],
    pub runtime_bindings: &'static [HalaTextRuntimeBinding],
    pub capability_commitments: &'static [HalaTextCapabilityCommitment],
    pub promotion_milestones: &'static [HalaTextPromotionMilestone],
    pub external_bridge_plans: &'static [HalaTextExternalBridgePlan],
    pub formal_asset_return_paths: &'static [HalaTextFormalAssetReturnPath],
    pub dependency_alignments: &'static [HalaTextDependencyAlignment],
    pub documentation_assets: &'static [HalaTextDocumentationAsset],
    pub stage_checklist: &'static [HalaTextStageChecklistItem],
    pub lexical_trace_samples: &'static [HalaTextLexicalTraceSampleEntry],
    pub all_lexical_trace_samples: &'static [HalaTextLexicalTraceSampleEntry],
    pub runtime_alignment: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub asset_paths: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaTextFoundationWorkspaceEntry {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub workspace_object_kind: &'static str,
    pub entry_id: String,
    pub foundation_packet: HalaTextFoundationPacket,
    pub corpus_catalog: Vec<HalaTextCorpusCatalogEntry>,
    pub literature_tasks: Vec<HalaTextLiteratureParsingTask>,
    pub term_glossary: Vec<HalaTextTermAliasRecord>,
    pub relation_samples: Vec<HalaTextEntityRelationSample>,
    pub formal_asset_return_paths: &'static [HalaTextFormalAssetReturnPath],
    pub formal_objects: &'static [HalaTextFormalObject],
    pub documentation_assets: &'static [HalaTextDocumentationAsset],
    pub stage_checklist: &'static [HalaTextStageChecklistItem],
    pub lexical_trace_samples: &'static [HalaTextLexicalTraceSampleEntry],
    pub acceptance_evaluation: HalaTextAcceptanceSuiteEvaluation,
    pub acceptance_case_reports: Vec<HalaTextAcceptanceCaseReport>,
    pub acceptance_gate_reports: Vec<HalaTextAcceptanceGateReport>,
    pub failing_gate_ids: Vec<String>,
    pub integration_targets: Vec<String>,
    pub asset_paths: Vec<String>,
    pub diagnostics: Vec<HalaTextRuntimeDiagnosticRecord>,
    pub audit_passed: bool,
    pub passed: bool,
}

pub const HALA_TEXT_WORKSPACE_OBJECT_KIND: &str = "workspace_entry";
pub const HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID: &str = "workspace_entry.text_foundation";

pub const HALA_TEXT_FORMAL_OBJECTS: [HalaTextFormalObject; 5] = [
    HalaTextFormalObject {
        object_id: "text_intake_report",
        display_name: "Text Intake Report",
        asset_path: "rsrc/hala-text/assets/text_foundation_freeze.json",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "text_intake_and_encoding_governance",
            "semantic_modeling_and_knowledge_extraction",
        ],
        integration_targets: &HALA_TEXT_INTEGRATION_TARGETS,
        schema_version: HALA_TEXT_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextFormalObject {
        object_id: "text_corpus_catalog",
        display_name: "Text Corpus Catalog",
        asset_path: "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        integration_targets: &HALA_TEXT_INTEGRATION_TARGETS,
        schema_version: HALA_TEXT_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextFormalObject {
        object_id: "literature_parsing_task_sheet",
        display_name: "Literature Parsing Task Sheet",
        asset_path: "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        integration_targets: &HALA_TEXT_INTEGRATION_TARGETS,
        schema_version: HALA_TEXT_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextFormalObject {
        object_id: "term_alias_glossary",
        display_name: "Term Alias Glossary",
        asset_path: "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        integration_targets: &HALA_TEXT_INTEGRATION_TARGETS,
        schema_version: HALA_TEXT_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextFormalObject {
        object_id: "entity_relation_sample_set",
        display_name: "Entity Relation Sample Set",
        asset_path: "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        integration_targets: &HALA_TEXT_INTEGRATION_TARGETS,
        schema_version: HALA_TEXT_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
];

pub const HALA_TEXT_OBJECT_SEMANTIC_CONTRACTS: [HalaTextObjectSemanticContract; 5] = [
    HalaTextObjectSemanticContract {
        object_id: "text_intake_report",
        record_kind: "text_intake_report",
        asset_path: "rsrc/hala-text/assets/text_foundation_freeze.json",
        primary_key: "document_id",
        field_names: &[
            "version_tag",
            "document_id",
            "asset_path",
            "format_kind",
            "source_encoding",
            "normalized_encoding",
            "declared_encoding",
            "byte_count",
            "character_count",
            "line_count",
            "record_count",
            "content_hash_fnv1a",
            "repair_count",
            "structure_profile",
            "metadata_fields",
            "metadata_declarations",
            "normalization_actions",
            "workspace_object_kind",
            "workflow_lane",
            "project_space_family",
            "integration_targets",
            "normalized_text",
            "diagnostics",
        ],
        integration_fields: &[
            "document_id",
            "asset_path",
            "workspace_object_kind",
            "workflow_lane",
            "project_space_family",
            "integration_targets",
        ],
        trace_fields: &[
            "version_tag",
            "metadata_fields",
            "metadata_declarations",
            "normalization_actions",
            "diagnostics",
        ],
        notes: "Generated runtime report that freezes intake routing and diagnostic semantics.",
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextObjectSemanticContract {
        object_id: "text_corpus_catalog",
        record_kind: "text_corpus_catalog_entry",
        asset_path: "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        primary_key: "corpus_id",
        field_names: &[
            "corpus_id",
            "display_name",
            "asset_path",
            "format_kind",
            "encoding",
            "commitment",
            "language_hint",
            "scenario",
            "source_type",
            "workspace_object_kind",
            "workflow_id",
            "acceptance_case_id",
            "project_space_family",
            "workflow_lanes",
            "acceptance_case_ids",
            "metadata_fields",
            "status",
            "integration_targets",
            "workspace_views",
            "reuse_targets",
            "comparison_group",
            "archive_policy",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        integration_fields: &[
            "asset_path",
            "workspace_object_kind",
            "workflow_id",
            "workflow_lanes",
            "acceptance_case_id",
            "acceptance_case_ids",
            "project_space_family",
            "integration_targets",
            "workspace_views",
            "reuse_targets",
        ],
        trace_fields: &[
            "metadata_fields",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        notes: "Workspace-facing corpus directory entry for view, reuse, compare, and archive.",
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextObjectSemanticContract {
        object_id: "literature_parsing_task_sheet",
        record_kind: "literature_parsing_task_sheet",
        asset_path: "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        primary_key: "task_id",
        field_names: &[
            "task_id",
            "title",
            "scenario",
            "primary_role",
            "input_object",
            "output_object",
            "workflow_id",
            "acceptance_case_id",
            "asset_path",
            "workspace_object_kind",
            "commitment",
            "input_corpus_ids",
            "required_outputs",
            "workflow_lanes",
            "scheduler_lane",
            "downstream_workflows",
            "template_ids",
            "required_bridge_ids",
            "acceptance_case_ids",
            "status",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        integration_fields: &[
            "asset_path",
            "workspace_object_kind",
            "workflow_id",
            "workflow_lanes",
            "scheduler_lane",
            "downstream_workflows",
            "template_ids",
            "required_bridge_ids",
            "input_object",
            "output_object",
        ],
        trace_fields: &[
            "acceptance_case_id",
            "acceptance_case_ids",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        notes: "Formal task object that anchors real workflows onto frozen scheduler and template lanes.",
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextObjectSemanticContract {
        object_id: "term_alias_glossary",
        record_kind: "term_alias_glossary",
        asset_path: "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        primary_key: "term_id",
        field_names: &[
            "term_id",
            "canonical_name",
            "primary_alias",
            "domain",
            "definition",
            "aliases",
            "alias_descriptors",
            "workspace_object_kind",
            "provenance",
            "asset_path",
            "revision",
            "owner_workflows",
            "lineage_tags",
            "diagnostic_labels",
            "metadata",
            "status",
            "alias_count",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        integration_fields: &[
            "workspace_object_kind",
            "provenance",
            "asset_path",
            "owner_workflows",
            "metadata",
        ],
        trace_fields: &[
            "revision",
            "lineage_tags",
            "diagnostic_labels",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        notes: "Traceable terminology asset with explicit alias provenance and revision history.",
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
    HalaTextObjectSemanticContract {
        object_id: "entity_relation_sample_set",
        record_kind: "entity_relation_sample_set",
        asset_path: "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        primary_key: "sample_id",
        field_names: &[
            "sample_id",
            "scenario",
            "source_corpus_id",
            "text",
            "head_term_id",
            "tail_term_id",
            "relation_type",
            "evidence_text",
            "asset_path",
            "workspace_object_kind",
            "consumer_workflows",
            "entities",
            "relations",
            "entity_ids",
            "relation_ids",
            "entity_count",
            "relation_count",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        integration_fields: &[
            "asset_path",
            "workspace_object_kind",
            "source_corpus_id",
            "consumer_workflows",
        ],
        trace_fields: &[
            "entity_ids",
            "relation_ids",
            "version_tag",
            "version_trace",
            "version_trace_count",
            "diagnostic_trace_count",
            "diagnostics",
        ],
        notes: "Formal relation example object used without downstream renaming.",
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
    },
];

pub const HALA_TEXT_WORKFLOWS: [HalaTextWorkflowContract; 3] = [
    HalaTextWorkflowContract {
        workflow_id: "text_intake_and_encoding_governance",
        display_name: "Text Intake And Encoding Governance",
        required_objects: &["text_intake_report", "text_corpus_catalog"],
        outputs: &["text_intake_report", "text_corpus_catalog"],
        commitment: HalaTextCommitmentLevel::PublicMainline,
    },
    HalaTextWorkflowContract {
        workflow_id: "terminology_and_structure_parsing",
        display_name: "Terminology And Structure Parsing",
        required_objects: &[
            "text_corpus_catalog",
            "literature_parsing_task_sheet",
            "term_alias_glossary",
        ],
        outputs: &["term_alias_glossary", "entity_relation_sample_set"],
        commitment: HalaTextCommitmentLevel::PublicMainline,
    },
    HalaTextWorkflowContract {
        workflow_id: "semantic_modeling_and_knowledge_extraction",
        display_name: "Semantic Modeling And Knowledge Extraction",
        required_objects: &[
            "text_intake_report",
            "term_alias_glossary",
            "entity_relation_sample_set",
        ],
        outputs: &["entity_relation_sample_set"],
        commitment: HalaTextCommitmentLevel::PublicMainline,
    },
];

pub const HALA_TEXT_ACCEPTANCE_CASES: [HalaTextAcceptanceCase; 8] = [
    HalaTextAcceptanceCase {
        case_id: "txt_research_review_utf8",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "scientific literature review baseline intake",
        format_kind: "txt",
        asset_path: "rsrc/hala-text/corpora/research_review_utf8.txt",
        expected_encoding: "utf-8",
        expected_record_count: 1,
        min_character_count: 180,
        min_record_count: 0,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        public: true,
    },
    HalaTextAcceptanceCase {
        case_id: "txt_research_review_latin1",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "scientific literature review legacy latin-1 intake",
        format_kind: "txt",
        asset_path: "rsrc/hala-text/corpora/research_review_latin1.txt",
        expected_encoding: "latin-1",
        expected_record_count: 1,
        min_character_count: 180,
        min_record_count: 0,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        public: true,
    },
    HalaTextAcceptanceCase {
        case_id: "csv_enterprise_knowledge_rows",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "enterprise knowledge base row intake",
        format_kind: "csv",
        asset_path: "rsrc/hala-text/corpora/enterprise_kb.csv",
        expected_encoding: "utf-8",
        expected_record_count: 3,
        min_character_count: 0,
        min_record_count: 3,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "semantic_modeling_and_knowledge_extraction",
        ],
        public: true,
    },
    HalaTextAcceptanceCase {
        case_id: "csv_enterprise_knowledge_cp1252_rows",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "enterprise knowledge base cp1252 row intake",
        format_kind: "csv",
        asset_path: "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
        expected_encoding: "cp1252",
        expected_record_count: 3,
        min_character_count: 0,
        min_record_count: 3,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "semantic_modeling_and_knowledge_extraction",
        ],
        public: true,
    },
    HalaTextAcceptanceCase {
        case_id: "jsonl_paper_sections_stream",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "JSONL paper section stream for structured parsing",
        format_kind: "jsonl",
        asset_path: "rsrc/hala-text/corpora/paper_sections.jsonl",
        expected_encoding: "utf-8",
        expected_record_count: 3,
        min_character_count: 0,
        min_record_count: 3,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        public: true,
    },
    HalaTextAcceptanceCase {
        case_id: "jsonl_paper_sections_utf16_stream",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "UTF-16 JSONL paper section stream for structured parsing",
        format_kind: "jsonl",
        asset_path: "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        expected_encoding: "utf-16-le",
        expected_record_count: 3,
        min_character_count: 0,
        min_record_count: 3,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        public: true,
    },
    HalaTextAcceptanceCase {
        case_id: "xml_jats_metadata_probe",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "JATS metadata probe kept for internal validation only",
        format_kind: "jats",
        asset_path: "rsrc/hala-text/corpora/jats_metadata.xml",
        expected_encoding: "utf-8",
        expected_record_count: 1,
        min_character_count: 120,
        min_record_count: 0,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        public: false,
    },
    HalaTextAcceptanceCase {
        case_id: "xml_tei_metadata_probe",
        stage: HalaTextStage::FoundationFrozen,
        scenario: "TEI metadata probe kept for internal validation only",
        format_kind: "tei",
        asset_path: "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        expected_encoding: "utf-8",
        expected_record_count: 1,
        min_character_count: 120,
        min_record_count: 0,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        public: false,
    },
];

pub const HALA_TEXT_ACCEPTANCE_GATES: [HalaTextAcceptanceGate; 10] = [
    HalaTextAcceptanceGate {
        gate_id: "gate.text.public_case_pass_ratio",
        dimension: HalaTextGateDimension::ParsingCorrectness,
        metric_id: "public_case_pass_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/research_review_latin1.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.public_encoding_variants",
        dimension: HalaTextGateDimension::ParsingCorrectness,
        metric_id: "public_encoding_variant_count",
        comparator: ">=",
        threshold: 4.0,
        unit: "count",
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/research_review_latin1.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.decoded_character_ratio",
        dimension: HalaTextGateDimension::ParsingCorrectness,
        metric_id: "min_decoded_character_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/research_review_latin1.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.control_code_residue",
        dimension: HalaTextGateDimension::ParsingCorrectness,
        metric_id: "max_control_code_residue",
        comparator: "<=",
        threshold: 0.0,
        unit: "count",
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/research_review_latin1.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.term_fields",
        dimension: HalaTextGateDimension::RetrievalAndExtraction,
        metric_id: "term_alias_field_completion",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &["rsrc/hala-text/assets/term_glossary_aliases.jsonl"],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.relation_fields",
        dimension: HalaTextGateDimension::RetrievalAndExtraction,
        metric_id: "relation_sample_field_completion",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &["rsrc/hala-text/assets/entity_relation_samples.jsonl"],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.task_sheet_fields",
        dimension: HalaTextGateDimension::RetrievalAndExtraction,
        metric_id: "task_sheet_field_completion",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &["rsrc/hala-text/assets/literature_parsing_tasks.jsonl"],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.lexical_trace_fields",
        dimension: HalaTextGateDimension::RetrievalAndExtraction,
        metric_id: "lexical_trace_field_completion",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &["rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl"],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.bytes_per_character",
        dimension: HalaTextGateDimension::ThroughputAndMemory,
        metric_id: "max_normalized_bytes_per_character",
        comparator: "<=",
        threshold: 4.0,
        unit: "ratio",
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/research_review_latin1.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
    },
    HalaTextAcceptanceGate {
        gate_id: "gate.text.metadata_overhead",
        dimension: HalaTextGateDimension::ThroughputAndMemory,
        metric_id: "max_metadata_overhead_ratio",
        comparator: "<=",
        threshold: 0.2,
        unit: "ratio",
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/research_review_latin1.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
    },
];

pub const HALA_TEXT_TEMPLATE_ASSETS: [HalaTextTemplateAsset; 8] = [
    HalaTextTemplateAsset {
        template_id: "template.review.txt",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_id: "text_intake_and_encoding_governance",
        asset_path: "rsrc/hala-text/corpora/research_review_utf8.txt",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        reference_profile: "grobid_object_model_baseline",
    },
    HalaTextTemplateAsset {
        template_id: "template.review.latin1.txt",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_id: "text_intake_and_encoding_governance",
        asset_path: "rsrc/hala-text/corpora/research_review_latin1.txt",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        reference_profile: "grobid_object_model_baseline",
    },
    HalaTextTemplateAsset {
        template_id: "template.enterprise.csv",
        scenario: "enterprise_knowledge_base_construction",
        workflow_id: "text_intake_and_encoding_governance",
        asset_path: "rsrc/hala-text/corpora/enterprise_kb.csv",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        reference_profile: "elasticsearch_interop_threshold",
    },
    HalaTextTemplateAsset {
        template_id: "template.enterprise.cp1252.csv",
        scenario: "enterprise_knowledge_base_construction",
        workflow_id: "text_intake_and_encoding_governance",
        asset_path: "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        reference_profile: "elasticsearch_interop_threshold",
    },
    HalaTextTemplateAsset {
        template_id: "template.sections.jsonl",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_id: "terminology_and_structure_parsing",
        asset_path: "rsrc/hala-text/corpora/paper_sections.jsonl",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        reference_profile: "huggingface_workflow_reference",
    },
    HalaTextTemplateAsset {
        template_id: "template.sections.utf16.jsonl",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_id: "terminology_and_structure_parsing",
        asset_path: "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        reference_profile: "huggingface_workflow_reference",
    },
    HalaTextTemplateAsset {
        template_id: "template.jats.xml",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_id: "terminology_and_structure_parsing",
        asset_path: "rsrc/hala-text/corpora/jats_metadata.xml",
        commitment: HalaTextCommitmentLevel::InternalValidation,
        reference_profile: "grobid_object_model_baseline",
    },
    HalaTextTemplateAsset {
        template_id: "template.tei.xml",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_id: "terminology_and_structure_parsing",
        asset_path: "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        commitment: HalaTextCommitmentLevel::InternalValidation,
        reference_profile: "grobid_object_model_baseline",
    },
];

pub const HALA_TEXT_RUNTIME_BINDINGS: [HalaTextRuntimeBinding; 5] = [
    HalaTextRuntimeBinding {
        binding_id: "runtime.error_model",
        shared_layer: "unified_runtime_and_error_model",
        target: "hala.core.foundation.DiagnosticRecord",
        status: "required",
        diagnostic_label: "runtime.error_model",
        notes: "Text diagnostics reuse the shared runtime error object.",
    },
    HalaTextRuntimeBinding {
        binding_id: "runtime.diagnostic_tags",
        shared_layer: "unified_runtime_and_error_model",
        target: "hala.core.foundation.DiagnosticSeverity",
        status: "required",
        diagnostic_label: "runtime.diagnostic_tags",
        notes: "Text diagnostics stay on the shared diagnostic tag vocabulary.",
    },
    HalaTextRuntimeBinding {
        binding_id: "memory.object_pool",
        shared_layer: "allocator_and_object_pool",
        target: "csrc/legacy/text/hala_text_intake.h reusable buffer contract",
        status: "required",
        diagnostic_label: "memory.object_pool",
        notes: "Normalization buffers reuse the shared reusable buffer contract.",
    },
    HalaTextRuntimeBinding {
        binding_id: "array.tensor_sparse_container",
        shared_layer: "array_tensor_sparse_container",
        target: "shared array and sparse container lane",
        status: "required",
        diagnostic_label: "array.tensor_sparse_container",
        notes: "Term staging and inverted-index preparation avoid private containers.",
    },
    HalaTextRuntimeBinding {
        binding_id: "task_scheduler",
        shared_layer: "task_scheduler",
        target: "unified scheduler lanes",
        status: "required",
        diagnostic_label: "task_scheduler",
        notes: "Batch intake and bridge tasks remain on the unified scheduler lanes.",
    },
];

pub const HALA_TEXT_WORKFLOW_SERVICES: [HalaTextWorkflowService; 3] = [
    HalaTextWorkflowService {
        workflow_id: "text_intake_and_encoding_governance",
        status: "public",
        entrypoints: &["text_intake_report", "text_corpus_catalog"],
    },
    HalaTextWorkflowService {
        workflow_id: "terminology_and_structure_parsing",
        status: "public",
        entrypoints: &["literature_parsing_task_sheet", "term_alias_glossary"],
    },
    HalaTextWorkflowService {
        workflow_id: "semantic_modeling_and_knowledge_extraction",
        status: "public",
        entrypoints: &[
            "text_intake_report",
            "term_alias_glossary",
            "entity_relation_sample_set",
        ],
    },
];

pub const HALA_TEXT_SHARED_FOUNDATION_ENTRIES: [HalaTextFoundationAlignmentEntry; 5] = [
    HalaTextFoundationAlignmentEntry {
        alignment_id: "runtime_error_model",
        summary: "hala.core.foundation.DiagnosticRecord",
    },
    HalaTextFoundationAlignmentEntry {
        alignment_id: "allocator_and_object_pool",
        summary: "csrc/legacy/text/hala_text_intake.h reusable buffer contract",
    },
    HalaTextFoundationAlignmentEntry {
        alignment_id: "array_tensor_sparse_container",
        summary: "record counting and inverted index staging must reuse shared containers",
    },
    HalaTextFoundationAlignmentEntry {
        alignment_id: "numeric_special_core",
        summary: "statistical estimation beyond heuristics must be upstreamed before expansion",
    },
    HalaTextFoundationAlignmentEntry {
        alignment_id: "task_scheduler",
        summary: "batch intake and encoding governance must stay on the unified scheduler lanes",
    },
];

pub const HALA_TEXT_ACCEPTANCE_THRESHOLD_ENTRIES: [HalaTextAcceptanceThresholdEntry; 11] = [
    HalaTextAcceptanceThresholdEntry {
        profile_id: "parsing_correctness",
        metric_id: "required_public_formats",
        value_type: "string_list",
        comparator: "contains_all",
        threshold: 3.0,
        unit: "set",
        values: &["txt", "csv", "jsonl"],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "parsing_correctness",
        metric_id: "required_public_encodings",
        value_type: "string_list",
        comparator: "contains_all",
        threshold: 4.0,
        unit: "set",
        values: &["utf-8", "latin-1", "cp1252", "utf-16-le"],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "parsing_correctness",
        metric_id: "min_public_encoding_variant_count",
        value_type: "numeric",
        comparator: ">=",
        threshold: 4.0,
        unit: "count",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "parsing_correctness",
        metric_id: "max_control_code_residue",
        value_type: "numeric",
        comparator: "<=",
        threshold: 0.0,
        unit: "count",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "parsing_correctness",
        metric_id: "min_decoded_character_ratio",
        value_type: "numeric",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "retrieval_and_extraction_effect",
        metric_id: "min_term_alias_field_completion",
        value_type: "numeric",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "retrieval_and_extraction_effect",
        metric_id: "min_relation_sample_field_completion",
        value_type: "numeric",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "retrieval_and_extraction_effect",
        metric_id: "min_task_sheet_field_completion",
        value_type: "numeric",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "retrieval_and_extraction_effect",
        metric_id: "min_lexical_trace_field_completion",
        value_type: "numeric",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "throughput_and_memory_efficiency",
        metric_id: "max_normalized_bytes_per_character",
        value_type: "numeric",
        comparator: "<=",
        threshold: 4.0,
        unit: "ratio",
        values: &[],
    },
    HalaTextAcceptanceThresholdEntry {
        profile_id: "throughput_and_memory_efficiency",
        metric_id: "max_metadata_overhead_ratio",
        value_type: "numeric",
        comparator: "<=",
        threshold: 0.2,
        unit: "ratio",
        values: &[],
    },
];

pub const HALA_TEXT_BRIDGE_POLICY_ENTRIES: [HalaTextBridgePolicyEntry; 3] = [
    HalaTextBridgePolicyEntry {
        policy_id: "temporary_bridges_must_declare_scope",
        statement: "Any PDF, EPUB, Office, or XML bridge must declare replacement scope inside the formal packet.",
    },
    HalaTextBridgePolicyEntry {
        policy_id: "replacement_plan_required",
        statement: "External bridge usage must carry an in-repo exit plan before first usable capability stage.",
    },
    HalaTextBridgePolicyEntry {
        policy_id: "core_encoding_detection_stays_in_house",
        statement: "Encoding detection and repair remain first-party implementations.",
    },
];

pub const HALA_TEXT_CAPABILITY_COMMITMENTS: [HalaTextCapabilityCommitment; 8] = [
    HalaTextCapabilityCommitment {
        capability_id: "encoding_detection_and_repair",
        display_name: "Encoding Detection And Repair",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        formal_objects: &["text_intake_report", "text_corpus_catalog"],
        acceptance_gate_ids: &[
            "gate.text.public_case_pass_ratio",
            "gate.text.public_encoding_variants",
            "gate.text.decoded_character_ratio",
            "gate.text.control_code_residue",
        ],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "frozen_public_mainline",
    },
    HalaTextCapabilityCommitment {
        capability_id: "text_cleaning_and_utf8_normalization",
        display_name: "Text Cleaning And UTF-8 Normalization",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        formal_objects: &["text_intake_report", "text_corpus_catalog"],
        acceptance_gate_ids: &[
            "gate.text.public_case_pass_ratio",
            "gate.text.bytes_per_character",
            "gate.text.metadata_overhead",
        ],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "frozen_public_mainline",
    },
    HalaTextCapabilityCommitment {
        capability_id: "corpus_metadata_backbone",
        display_name: "Corpus Metadata Backbone",
        commitment: HalaTextCommitmentLevel::PublicMainline,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        formal_objects: &[
            "text_corpus_catalog",
            "literature_parsing_task_sheet",
            "term_alias_glossary",
            "entity_relation_sample_set",
        ],
        acceptance_gate_ids: &[
            "gate.text.term_fields",
            "gate.text.relation_fields",
            "gate.text.task_sheet_fields",
            "gate.text.metadata_overhead",
        ],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "frozen_public_mainline",
    },
    HalaTextCapabilityCommitment {
        capability_id: "rule_lexical_analysis",
        display_name: "Rule Lexical Analysis",
        commitment: HalaTextCommitmentLevel::InternalValidation,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        formal_objects: &["term_alias_glossary", "entity_relation_sample_set"],
        acceptance_gate_ids: &[
            "gate.text.lexical_trace_fields",
            "gate.text.term_fields",
            "gate.text.relation_fields",
        ],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "first_usable_capability",
    },
    HalaTextCapabilityCommitment {
        capability_id: "subword_tokenization_and_benchmarking",
        display_name: "Subword Tokenization And Benchmarking",
        commitment: HalaTextCommitmentLevel::InternalValidation,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        formal_objects: &[
            "text_intake_report",
            "literature_parsing_task_sheet",
            "term_alias_glossary",
        ],
        acceptance_gate_ids: &[
            "gate.text.lexical_trace_fields",
            "gate.text.task_sheet_fields",
        ],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "first_usable_capability",
    },
    HalaTextCapabilityCommitment {
        capability_id: "entity_relation_seeding",
        display_name: "Entity Relation Seeding",
        commitment: HalaTextCommitmentLevel::InternalValidation,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        formal_objects: &["term_alias_glossary", "entity_relation_sample_set"],
        acceptance_gate_ids: &[
            "gate.text.lexical_trace_fields",
            "gate.text.term_fields",
            "gate.text.relation_fields",
        ],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "cross_module_coordination",
    },
    HalaTextCapabilityCommitment {
        capability_id: "inverted_index_and_bm25_alignment",
        display_name: "Inverted Index And BM25 Alignment",
        commitment: HalaTextCommitmentLevel::InternalValidation,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        formal_objects: &[
            "text_intake_report",
            "text_corpus_catalog",
            "term_alias_glossary",
            "entity_relation_sample_set",
        ],
        acceptance_gate_ids: &[
            "gate.text.public_case_pass_ratio",
            "gate.text.term_fields",
            "gate.text.relation_fields",
            "gate.text.task_sheet_fields",
        ],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "cross_module_coordination",
    },
    HalaTextCapabilityCommitment {
        capability_id: "pdf_epub_office_bridge_import",
        display_name: "PDF EPUB Office Bridge Import",
        commitment: HalaTextCommitmentLevel::InternalValidation,
        stage: HalaTextStage::FoundationFrozen,
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        formal_objects: &["text_intake_report", "text_corpus_catalog"],
        acceptance_gate_ids: &["gate.text.public_case_pass_ratio"],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: "first_party_replacement_required",
    },
];

pub const HALA_TEXT_PROMOTION_MILESTONES: [HalaTextPromotionMilestone; 5] = [
    HalaTextPromotionMilestone {
        milestone_id: "promote.encoding_detection_and_repair.mainline",
        capability_id: "encoding_detection_and_repair",
        current_stage: HalaTextStage::FoundationFrozen,
        target_stage: HalaTextStage::FoundationFrozen,
        owner_workflows: &["text_intake_and_encoding_governance"],
        required_gate_ids: &[
            "gate.text.public_case_pass_ratio",
            "gate.text.public_encoding_variants",
            "gate.text.decoded_character_ratio",
            "gate.text.control_code_residue",
        ],
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/research_review_latin1.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
        exit_criteria: &[
            "stable_utf8_latin1_cp1252_utf16_public_cases",
            "unified_runtime_diagnostics_and_formal_reports",
        ],
    },
    HalaTextPromotionMilestone {
        milestone_id: "promote.rule_lexical_analysis.mainline",
        capability_id: "rule_lexical_analysis",
        current_stage: HalaTextStage::FoundationFrozen,
        target_stage: HalaTextStage::FirstUsableCapability,
        owner_workflows: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_gate_ids: &[
            "gate.text.lexical_trace_fields",
            "gate.text.term_fields",
            "gate.text.relation_fields",
        ],
        evidence_assets: &[
            "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            "rsrc/hala-text/assets/entity_relation_samples.jsonl",
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        ],
        exit_criteria: &[
            "stable_diagnostic_steps",
            "traceable_rule_identifiers",
            "shared_error_vocabulary",
            "benchmark_reproducibility",
        ],
    },
    HalaTextPromotionMilestone {
        milestone_id: "promote.subword_tokenization_and_benchmarking.mainline",
        capability_id: "subword_tokenization_and_benchmarking",
        current_stage: HalaTextStage::FoundationFrozen,
        target_stage: HalaTextStage::FirstUsableCapability,
        owner_workflows: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_gate_ids: &[
            "gate.text.lexical_trace_fields",
            "gate.text.task_sheet_fields",
        ],
        evidence_assets: &[
            "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        ],
        exit_criteria: &[
            "shared_error_vocabulary",
            "stable_benchmark_labels",
            "tokenizer_failure_language_unified",
        ],
    },
    HalaTextPromotionMilestone {
        milestone_id: "promote.entity_relation_seeding.coord",
        capability_id: "entity_relation_seeding",
        current_stage: HalaTextStage::FoundationFrozen,
        target_stage: HalaTextStage::CrossModuleCoordination,
        owner_workflows: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_gate_ids: &[
            "gate.text.lexical_trace_fields",
            "gate.text.term_fields",
            "gate.text.relation_fields",
        ],
        evidence_assets: &[
            "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            "rsrc/hala-text/assets/entity_relation_samples.jsonl",
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        ],
        exit_criteria: &[
            "glossary_alias_matches_reproducible",
            "connector_relation_rules_traceable",
            "evidence_text_and_formal_term_ids_preserved",
        ],
    },
    HalaTextPromotionMilestone {
        milestone_id: "promote.inverted_index_and_bm25_alignment.coord",
        capability_id: "inverted_index_and_bm25_alignment",
        current_stage: HalaTextStage::FoundationFrozen,
        target_stage: HalaTextStage::CrossModuleCoordination,
        owner_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_gate_ids: &[
            "gate.text.public_case_pass_ratio",
            "gate.text.term_fields",
            "gate.text.relation_fields",
            "gate.text.task_sheet_fields",
        ],
        evidence_assets: &[
            "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
            "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        ],
        exit_criteria: &[
            "bm25_workflow_attached_to_formal_assets",
            "no_format_specific_temp_scripts",
        ],
    },
];

pub const HALA_TEXT_EXTERNAL_BRIDGE_PLANS: [HalaTextExternalBridgePlan; 4] = [
    HalaTextExternalBridgePlan {
        bridge_id: "bridge.pdf_import",
        source_family: "pdf",
        target_objects: &["text_intake_report", "text_corpus_catalog"],
        workflow_lanes: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        commitment: HalaTextCommitmentLevel::InternalValidation,
        scope: "Metadata extraction and line recovery only.",
        replacement_plan: "Replace with first-party PDF intake before public promotion.",
        exit_condition:
            "Unified intake report and visualization work without external parser dependence.",
        fallback_path: "Keep PDF bridge off public mainline and emit scoped diagnostics.",
        diagnostic_code: "HALA_TEXT_BRIDGE_SCOPE_PDF",
    },
    HalaTextExternalBridgePlan {
        bridge_id: "bridge.epub_import",
        source_family: "epub",
        target_objects: &["text_intake_report", "text_corpus_catalog"],
        workflow_lanes: &["text_intake_and_encoding_governance"],
        commitment: HalaTextCommitmentLevel::InternalValidation,
        scope: "Validation-only packaged text extraction.",
        replacement_plan: "Replace with first-party EPUB intake before public promotion.",
        exit_condition: "EPUB chapter streams enter unified intake and project objects.",
        fallback_path: "Disable public export for bridge-only EPUB runs.",
        diagnostic_code: "HALA_TEXT_BRIDGE_SCOPE_EPUB",
    },
    HalaTextExternalBridgePlan {
        bridge_id: "bridge.office_import",
        source_family: "office",
        target_objects: &["text_intake_report", "text_corpus_catalog"],
        workflow_lanes: &["text_intake_and_encoding_governance"],
        commitment: HalaTextCommitmentLevel::InternalValidation,
        scope: "DOCX and PPTX extraction for validation only.",
        replacement_plan: "Replace with first-party Office intake after metadata parity.",
        exit_condition: "Office-derived text feeds unified reports and database consumers.",
        fallback_path: "Prevent bridge path from becoming a silent default.",
        diagnostic_code: "HALA_TEXT_BRIDGE_SCOPE_OFFICE",
    },
    HalaTextExternalBridgePlan {
        bridge_id: "bridge.xml_structure_probe",
        source_family: "xml",
        target_objects: &[
            "text_intake_report",
            "text_corpus_catalog",
            "term_alias_glossary",
        ],
        workflow_lanes: &["terminology_and_structure_parsing"],
        commitment: HalaTextCommitmentLevel::InternalValidation,
        scope: "XML JATS and TEI probing during foundation freeze only.",
        replacement_plan: "Promote first-party XML walkers before public XML commitment.",
        exit_condition:
            "Structured metadata lands in formal objects without hidden bridge assumptions.",
        fallback_path: "Keep XML bridge scoped to internal validation.",
        diagnostic_code: "HALA_TEXT_BRIDGE_SCOPE_XML",
    },
];

pub const HALA_TEXT_FORMAL_ASSET_RETURN_PATHS: [HalaTextFormalAssetReturnPath; 5] = [
    HalaTextFormalAssetReturnPath {
        asset_id: "text_intake_report",
        return_target: "text_intake_report",
        source_workflows: &[
            "text_intake_and_encoding_governance",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_stage: HalaTextStage::FoundationFrozen,
    },
    HalaTextFormalAssetReturnPath {
        asset_id: "text_corpus_catalog",
        return_target: "text_corpus_catalog",
        source_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_stage: HalaTextStage::FoundationFrozen,
    },
    HalaTextFormalAssetReturnPath {
        asset_id: "literature_parsing_task_sheet",
        return_target: "literature_parsing_task_sheet",
        source_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        required_stage: HalaTextStage::FoundationFrozen,
    },
    HalaTextFormalAssetReturnPath {
        asset_id: "term_alias_glossary",
        return_target: "term_alias_glossary",
        source_workflows: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_stage: HalaTextStage::FoundationFrozen,
    },
    HalaTextFormalAssetReturnPath {
        asset_id: "entity_relation_sample_set",
        return_target: "entity_relation_sample_set",
        source_workflows: &[
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        required_stage: HalaTextStage::FoundationFrozen,
    },
];

pub const HALA_TEXT_DEPENDENCY_ALIGNMENTS: [HalaTextDependencyAlignment; 7] = [
    HalaTextDependencyAlignment {
        relation_id: "relation.workflow.text_intake",
        target_id: "text_intake_and_encoding_governance",
        target_label: "Text Intake And Encoding Governance",
        target_type: "workflow",
        relation_kind: "serves_workflow",
        status: "frozen",
        contract_summary: "Encoding detection, normalization, and formal intake reports are public inputs to the text intake lane.",
        evidence_assets: &[
            "rsrc/hala-text/assets/text_foundation_freeze.json",
            "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        ],
        notes: "Owns the public TXT/CSV/JSONL intake promise.",
    },
    HalaTextDependencyAlignment {
        relation_id: "relation.workflow.terminology",
        target_id: "terminology_and_structure_parsing",
        target_label: "Terminology And Structure Parsing",
        target_type: "workflow",
        relation_kind: "serves_workflow",
        status: "frozen",
        contract_summary: "Task sheets, glossary assets, lexical traces, and XML probes feed terminology and structure parsing.",
        evidence_assets: &[
            "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        ],
        notes: "Rule lexical analysis stays internal validation until first usable capability.",
    },
    HalaTextDependencyAlignment {
        relation_id: "relation.workflow.semantic_modeling",
        target_id: "semantic_modeling_and_knowledge_extraction",
        target_label: "Semantic Modeling And Knowledge Extraction",
        target_type: "workflow",
        relation_kind: "serves_workflow",
        status: "frozen",
        contract_summary: "Normalized intake reports, glossary records, and relation examples are the frozen handoff into semantic modeling.",
        evidence_assets: &[
            "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
            "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        ],
        notes: "Keeps BM25 and relation seeding attached to formal text assets.",
    },
    HalaTextDependencyAlignment {
        relation_id: "relation.foundation.runtime",
        target_id: "unified_runtime_and_error_model",
        target_label: "Unified Runtime And Error Model",
        target_type: "shared_layer",
        relation_kind: "shared_foundation_dependency",
        status: "frozen",
        contract_summary: "Text intake, acceptance, and lexical diagnostics reuse the shared runtime diagnostic object and tag vocabulary.",
        evidence_assets: &["rsrc/hala-text/assets/text_foundation_freeze.json"],
        notes: "No second exception language is allowed for text failures.",
    },
    HalaTextDependencyAlignment {
        relation_id: "relation.reference.huggingface",
        target_id: "huggingface_workflow_reference",
        target_label: "Hugging Face Transformers",
        target_type: "reference_profile",
        relation_kind: "workflow_reference_only",
        status: "frozen",
        contract_summary: "Workflow organization is a reference only; tokenization and failure semantics remain first-party.",
        evidence_assets: &[
            "rsrc/hala-text/assets/text_foundation_freeze.json",
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        ],
        notes: "Reference only, not a shipping dependency.",
    },
    HalaTextDependencyAlignment {
        relation_id: "relation.reference.grobid",
        target_id: "grobid_object_model_baseline",
        target_label: "GROBID",
        target_type: "reference_profile",
        relation_kind: "object_model_reference_only",
        status: "frozen",
        contract_summary: "GROBID informs scholarly object modeling and template design while XML output remains first-party.",
        evidence_assets: &[
            "rsrc/hala-text/corpora/jats_metadata.xml",
            "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        ],
        notes: "Reference only, not a shipping dependency.",
    },
    HalaTextDependencyAlignment {
        relation_id: "relation.reference.elasticsearch",
        target_id: "elasticsearch_interop_threshold",
        target_label: "Elasticsearch",
        target_type: "reference_profile",
        relation_kind: "capability_threshold_reference",
        status: "frozen",
        contract_summary: "Elasticsearch defines the interoperability floor for enterprise retrieval fields and template compatibility.",
        evidence_assets: &[
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        ],
        notes: "Reference threshold only, not a runtime dependency.",
    },
];

pub const HALA_TEXT_DOCUMENTATION_ASSETS: [HalaTextDocumentationAsset; 6] = [
    HalaTextDocumentationAsset {
        document_id: "doc.text.foundation.freeze.packet",
        title: "Text Foundation Freeze Packet",
        asset_path: "rsrc/hala-text/assets/text_foundation_freeze.json",
        coverage_tags: &[
            "functionality",
            "performance",
            "diagnostics",
            "documentation",
            "templates",
            "public_samples",
        ],
        primary_audience: "module_integrator",
        status: "frozen",
    },
    HalaTextDocumentationAsset {
        document_id: "doc.text.corpus.catalog",
        title: "Text Corpus Catalog Asset",
        asset_path: "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        coverage_tags: &["documentation", "public_samples"],
        primary_audience: "workspace_user",
        status: "frozen",
    },
    HalaTextDocumentationAsset {
        document_id: "doc.text.literature.tasks",
        title: "Literature Parsing Task Sheet Asset",
        asset_path: "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        coverage_tags: &["functionality", "documentation"],
        primary_audience: "scientific_literature_computing_researcher",
        status: "frozen",
    },
    HalaTextDocumentationAsset {
        document_id: "doc.text.lexical.trace.samples",
        title: "Rule Lexical Trace Sample Asset",
        asset_path: "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        coverage_tags: &["diagnostics", "templates"],
        primary_audience: "nlp_algorithm_engineer",
        status: "frozen",
    },
    HalaTextDocumentationAsset {
        document_id: "doc.text.acceptance.samples",
        title: "Frozen Public Acceptance Sample Set",
        asset_path: "rsrc/hala-text/corpora/paper_sections.jsonl",
        coverage_tags: &["performance", "public_samples"],
        primary_audience: "release_reviewer",
        status: "frozen",
    },
    HalaTextDocumentationAsset {
        document_id: "doc.text.tei.validation.sample",
        title: "TEI Metadata XML Validation Sample",
        asset_path: "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        coverage_tags: &["documentation", "templates"],
        primary_audience: "scientific_literature_computing_researcher",
        status: "frozen",
    },
];

pub const HALA_TEXT_STAGE_CHECKLIST: [HalaTextStageChecklistItem; 4] = [
    HalaTextStageChecklistItem {
        checklist_id: "freeze.object_semantics",
        area: "object_semantics",
        objective: "Freeze formal object semantics before capability expansion.",
        deliverables: &[
            "object_semantic_contracts",
            "text_intake_report",
            "text_corpus_catalog",
            "literature_parsing_task_sheet",
            "term_alias_glossary",
            "entity_relation_sample_set",
        ],
        completion_signal: "Formal object names, semantic contract fields, metadata fields, and return paths match across packet, workspace entry, and native tables.",
        status: "frozen",
        owner_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        evidence_assets: &[
            "rsrc/hala-text/assets/text_foundation_freeze.json",
            "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
            "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
            "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        ],
    },
    HalaTextStageChecklistItem {
        checklist_id: "freeze.shared_foundation_bindings",
        area: "shared_foundation",
        objective: "Declare shared runtime, memory, container, and scheduler reuse points in the frozen packet.",
        deliverables: &["runtime_bindings", "capability_commitments", "dependency_alignments"],
        completion_signal: "Diagnostics, reusable buffers, and scheduler lanes point to shared foundations instead of private forks.",
        status: "frozen",
        owner_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
        ],
        evidence_assets: &["rsrc/hala-text/assets/text_foundation_freeze.json"],
    },
    HalaTextStageChecklistItem {
        checklist_id: "freeze.acceptance_samples",
        area: "acceptance_samples",
        objective: "Freeze correctness, retrieval, and performance evidence on public sample corpora before first usable capability work.",
        deliverables: &[
            "acceptance_cases",
            "acceptance_gates",
            "text_corpus_catalog",
            "rule_lexical_trace_samples",
        ],
        completion_signal: "Public TXT, CSV, JSONL cases and internal XML probes produce reproducible diagnostics and thresholds.",
        status: "frozen",
        owner_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        evidence_assets: &[
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "rsrc/hala-text/corpora/enterprise_kb.csv",
            "rsrc/hala-text/corpora/paper_sections.jsonl",
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        ],
    },
    HalaTextStageChecklistItem {
        checklist_id: "freeze.promotion_and_bridge_boundary",
        area: "promotion_boundaries",
        objective: "Freeze public versus internal capability boundaries and bridge exit criteria.",
        deliverables: &[
            "capability_commitments",
            "promotion_milestones",
            "external_bridge_plans",
            "formal_asset_return_paths",
        ],
        completion_signal: "Encoding repair stays public, rule lexical analysis stays internal validation, and every bridge declares scope and exit criteria.",
        status: "frozen",
        owner_workflows: &[
            "text_intake_and_encoding_governance",
            "terminology_and_structure_parsing",
            "semantic_modeling_and_knowledge_extraction",
        ],
        evidence_assets: &[
            "rsrc/hala-text/assets/text_foundation_freeze.json",
            "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        ],
    },
];

pub const HALA_TEXT_LEXICAL_TRACE_SAMPLE_MESSAGE: &str =
    "Rule lexical trace sample is frozen for promotion review and benchmark comparison";
pub const HALA_TEXT_LEXICAL_TRACE_VERSION_TAG: &str = "text-lexical-trace.v1";
pub const HALA_TEXT_LEXICAL_TRACE_BENCHMARK_LABEL: &str = "stable_rule_chain_and_trace";
pub const HALA_TEXT_LEXICAL_TRACE_PROMOTION_TARGET: &str = "first_usable_capability";
pub const HALA_TEXT_LEXICAL_TRACE_READY_MESSAGE: &str =
    "Rule lexical trace is ready for internal validation and benchmark comparison";

const HALA_TEXT_RUNTIME_LEXICAL_DEFAULT_DOCUMENT_ID: &str = "text_document";
const HALA_TEXT_RUNTIME_LEXICAL_WORKFLOW_LANE: &str = "terminology_and_structure_parsing";
const HALA_TEXT_RUNTIME_LEXICAL_STATUS: &str = "internal_validation";
const HALA_TEXT_RUNTIME_LEXICAL_PUNCTUATION: &str = ".,;:!?()[]{}\"";

fn hala_text_runtime_lexical_char(text: &str, index: usize) -> Option<char> {
    text.get(index..)?.chars().next()
}

fn hala_text_runtime_lexical_word_start(ch: char) -> bool {
    ch.is_alphabetic() || matches!(ch, '_' | '\'') || !ch.is_ascii()
}

fn hala_text_runtime_lexical_word_continue(ch: char) -> bool {
    ch.is_alphanumeric() || matches!(ch, '_' | '\'' | '-' | '/') || !ch.is_ascii()
}

fn hala_text_runtime_record_rule(rules_seen: &mut Vec<String>, rule_id: &str) {
    if !rules_seen.iter().any(|item| item == rule_id) {
        rules_seen.push(rule_id.to_string());
    }
}

fn hala_text_runtime_line_count(text: &str) -> usize {
    if text.is_empty() {
        0
    } else {
        text.chars().filter(|ch| *ch == '\n').count() + 1
    }
}

pub fn hala_text_rule_lexical_trace(utf8_text: &str) -> HalaTextLexicalTrace {
    hala_text_rule_lexical_trace_utf8(utf8_text, HALA_TEXT_RUNTIME_LEXICAL_DEFAULT_DOCUMENT_ID)
}

pub fn hala_text_rule_lexical_trace_utf8(
    utf8_text: &str,
    document_id: &str,
) -> HalaTextLexicalTrace {
    let mut tokens = Vec::new();
    let mut rules_seen = Vec::new();
    let mut index = 0usize;
    let mut line = 1u64;
    let mut column = 1u64;
    let mut word_count = 0usize;
    let mut number_count = 0usize;
    let mut punctuation_count = 0usize;
    let mut symbol_count = 0usize;
    let mut separator_count = 0usize;
    let mut max_token_bytes = 0usize;

    while index < utf8_text.len() {
        let start_index = index;
        let start_line = line;
        let start_column = column;
        let ch = hala_text_runtime_lexical_char(utf8_text, index)
            .expect("lexical trace index must start at a valid codepoint boundary");
        let kind;
        let rule_id;

        if ch == '\n' {
            kind = HalaTextLexicalTokenKind::Separator;
            rule_id = "separator.newline";
            index += ch.len_utf8();
            line += 1;
            column = 1;
            separator_count += 1;
        } else if ch.is_whitespace() {
            kind = HalaTextLexicalTokenKind::Separator;
            rule_id = "separator.space";
            while let Some(current) = hala_text_runtime_lexical_char(utf8_text, index) {
                if !current.is_whitespace() || current == '\n' {
                    break;
                }
                index += current.len_utf8();
                column += 1;
            }
            separator_count += 1;
        } else if ch.is_ascii_digit() {
            let mut saw_dot = false;
            kind = HalaTextLexicalTokenKind::Number;
            rule_id = "number.ascii";
            while let Some(current) = hala_text_runtime_lexical_char(utf8_text, index) {
                if current.is_ascii_digit() {
                    index += current.len_utf8();
                    column += 1;
                    continue;
                }
                if !saw_dot && current == '.' {
                    let next_index = index + current.len_utf8();
                    if let Some(next_char) = hala_text_runtime_lexical_char(utf8_text, next_index) {
                        if next_char.is_ascii_digit() {
                            saw_dot = true;
                            index += current.len_utf8();
                            column += 1;
                            continue;
                        }
                    }
                }
                break;
            }
            number_count += 1;
        } else if hala_text_runtime_lexical_word_start(ch) {
            kind = HalaTextLexicalTokenKind::Word;
            rule_id = if ch.is_ascii() {
                "word.ascii"
            } else {
                "word.utf8"
            };
            while let Some(current) = hala_text_runtime_lexical_char(utf8_text, index) {
                if !hala_text_runtime_lexical_word_continue(current) {
                    break;
                }
                index += current.len_utf8();
                column += 1;
            }
            word_count += 1;
        } else if HALA_TEXT_RUNTIME_LEXICAL_PUNCTUATION.contains(ch) {
            kind = HalaTextLexicalTokenKind::Punctuation;
            rule_id = "punct.ascii";
            index += ch.len_utf8();
            column += 1;
            punctuation_count += 1;
        } else {
            kind = HalaTextLexicalTokenKind::Symbol;
            rule_id = if ch.is_ascii() {
                "symbol.ascii"
            } else {
                "symbol.utf8"
            };
            index += ch.len_utf8();
            column += 1;
            symbol_count += 1;
        }

        let surface = utf8_text[start_index..index].to_string();
        let byte_length = index - start_index;
        max_token_bytes = max_token_bytes.max(byte_length);
        hala_text_runtime_record_rule(&mut rules_seen, rule_id);
        tokens.push(HalaTextRuntimeLexicalToken {
            ordinal: tokens.len() as u32,
            kind,
            byte_offset: start_index as u64,
            byte_length: byte_length as u64,
            line: start_line,
            column: start_column,
            rule_id: rule_id.to_string(),
            surface,
        });
    }

    let token_count = tokens.len();
    HalaTextLexicalTrace {
        trace_id: format!("{}.lexical_trace", document_id),
        document_id: document_id.to_string(),
        asset_path: String::new(),
        scenario: String::new(),
        workflow_lane: HALA_TEXT_RUNTIME_LEXICAL_WORKFLOW_LANE.to_string(),
        benchmark_label: HALA_TEXT_LEXICAL_TRACE_BENCHMARK_LABEL.to_string(),
        promotion_target: HALA_TEXT_LEXICAL_TRACE_PROMOTION_TARGET.to_string(),
        rules_seen,
        tokens,
        token_count,
        word_count,
        number_count,
        punctuation_count,
        symbol_count,
        separator_count,
        line_count: hala_text_runtime_line_count(utf8_text),
        max_token_bytes,
        status: HALA_TEXT_RUNTIME_LEXICAL_STATUS.to_string(),
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG.to_string(),
        version_trace: Vec::new(),
        diagnostics: vec![HalaTextRuntimeDiagnosticRecord {
            code: "HALA_TEXT_LEXICAL_TRACE_READY".to_string(),
            severity: HalaTextDiagnosticSeverity::Info,
            message: HALA_TEXT_LEXICAL_TRACE_READY_MESSAGE.to_string(),
            context: vec![
                HalaTextRuntimeDiagnosticContextEntry {
                    key: "document_id".to_string(),
                    value: document_id.to_string(),
                },
                HalaTextRuntimeDiagnosticContextEntry {
                    key: "token_count".to_string(),
                    value: token_count.to_string(),
                },
            ],
        }],
    }
}

pub const HALA_TEXT_SUBWORD_BENCHMARK_LABEL: &str = "stable_subword_chain_and_coverage";
pub const HALA_TEXT_SUBWORD_PROMOTION_TARGET: &str = "first_usable_capability";
pub const HALA_TEXT_SUBWORD_VOCABULARY_SOURCE: &str = "frozen_task_and_term_seed";
pub const HALA_TEXT_SUBWORD_READY_MESSAGE: &str =
    "Subword tokenization benchmark is ready for promotion review";

const HALA_TEXT_SUBWORD_TASK_SHEET_JSONL: &str =
    include_str!("../assets/literature_parsing_tasks.jsonl");
const HALA_TEXT_SUBWORD_TERM_ALIAS_JSONL: &str =
    include_str!("../assets/term_glossary_aliases.jsonl");
const HALA_TEXT_CORPUS_CATALOG_JSONL: &str = include_str!("../assets/text_corpus_catalog.jsonl");
const HALA_TEXT_LITERATURE_TASKS_JSONL: &str =
    include_str!("../assets/literature_parsing_tasks.jsonl");
const HALA_TEXT_TERM_ALIAS_JSONL: &str = include_str!("../assets/term_glossary_aliases.jsonl");
const HALA_TEXT_ENTITY_RELATION_JSONL: &str =
    include_str!("../assets/entity_relation_samples.jsonl");
const HALA_TEXT_RESEARCH_REVIEW_UTF8_BYTES: &[u8] =
    include_bytes!("../corpora/research_review_utf8.txt");
const HALA_TEXT_RESEARCH_REVIEW_LATIN1_BYTES: &[u8] =
    include_bytes!("../corpora/research_review_latin1.txt");
const HALA_TEXT_ENTERPRISE_KB_UTF8_BYTES: &[u8] = include_bytes!("../corpora/enterprise_kb.csv");
const HALA_TEXT_ENTERPRISE_KB_CP1252_BYTES: &[u8] =
    include_bytes!("../corpora/enterprise_kb_cp1252.csv");
const HALA_TEXT_PAPER_SECTIONS_UTF8_BYTES: &[u8] =
    include_bytes!("../corpora/paper_sections.jsonl");
const HALA_TEXT_PAPER_SECTIONS_UTF16_BYTES: &[u8] =
    include_bytes!("../corpora/paper_sections_utf16.jsonl");
const HALA_TEXT_JATS_METADATA_BYTES: &[u8] = include_bytes!("../corpora/jats_metadata.xml");
const HALA_TEXT_TEI_METADATA_BYTES: &[u8] = include_bytes!("../corpora/tei_metadata.tei.xml");

static HALA_TEXT_RUNTIME_SUBWORD_VOCABULARY: OnceLock<Vec<String>> = OnceLock::new();
static HALA_TEXT_RUNTIME_CORPUS_CATALOG: OnceLock<Vec<HalaTextCorpusCatalogEntry>> =
    OnceLock::new();
static HALA_TEXT_RUNTIME_LITERATURE_TASKS: OnceLock<Vec<HalaTextLiteratureParsingTask>> =
    OnceLock::new();
static HALA_TEXT_RUNTIME_TERM_GLOSSARY: OnceLock<Vec<HalaTextTermAliasRecord>> = OnceLock::new();
static HALA_TEXT_RUNTIME_RELATION_SAMPLES: OnceLock<Vec<HalaTextEntityRelationSample>> =
    OnceLock::new();

fn hala_text_runtime_subword_diagnostic(
    code: &str,
    severity: HalaTextDiagnosticSeverity,
    message: &str,
    context: &[(&str, String)],
) -> HalaTextRuntimeDiagnosticRecord {
    HalaTextRuntimeDiagnosticRecord {
        code: code.to_string(),
        severity,
        message: message.to_string(),
        context: context
            .iter()
            .map(|(key, value)| HalaTextRuntimeDiagnosticContextEntry {
                key: (*key).to_string(),
                value: value.clone(),
            })
            .collect(),
    }
}

fn hala_text_subword_is_delimiter(ch: char) -> bool {
    matches!(ch, '-' | '_' | '/' | '\'')
}

fn hala_text_json_parse_string(text: &str) -> Option<(String, usize)> {
    let mut chars = text.char_indices();

    if chars.next()?.1 != '"' {
        return None;
    }

    let mut escaped = false;
    let mut value = String::new();
    for (index, ch) in chars {
        if escaped {
            let decoded = match ch {
                '"' => '"',
                '\\' => '\\',
                '/' => '/',
                'b' => '\u{0008}',
                'f' => '\u{000C}',
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                _ => ch,
            };
            value.push(decoded);
            escaped = false;
        } else if ch == '\\' {
            escaped = true;
        } else if ch == '"' {
            return Some((value, index + ch.len_utf8()));
        } else {
            value.push(ch);
        }
    }

    None
}

fn hala_text_json_string_field(line: &str, field: &str) -> Option<String> {
    let anchor = format!("\"{field}\":");
    let start = line.find(&anchor)?;
    let rest = line[start + anchor.len()..].trim_start();
    hala_text_json_parse_string(rest).map(|(value, _)| value)
}

fn hala_text_json_value_length(text: &str) -> Option<usize> {
    let first = text.chars().next()?;

    if first == '"' {
        return hala_text_json_parse_string(text).map(|(_, consumed)| consumed);
    }

    if first == '[' || first == '{' {
        let mut stack = vec![if first == '[' { ']' } else { '}' }];
        let mut in_string = false;
        let mut escaped = false;

        for (index, ch) in text.char_indices().skip(1) {
            if in_string {
                if escaped {
                    escaped = false;
                } else if ch == '\\' {
                    escaped = true;
                } else if ch == '"' {
                    in_string = false;
                }
                continue;
            }

            match ch {
                '"' => in_string = true,
                '[' => stack.push(']'),
                '{' => stack.push('}'),
                ']' | '}' => {
                    let expected = stack.pop()?;
                    if ch != expected {
                        return None;
                    }
                    if stack.is_empty() {
                        return Some(index + ch.len_utf8());
                    }
                }
                _ => {}
            }
        }
        return None;
    }

    for (index, ch) in text.char_indices() {
        if ch == ',' || ch == ']' || ch == '}' {
            return Some(index);
        }
    }

    Some(text.len())
}

fn hala_text_json_field_slice<'a>(line: &'a str, field: &str) -> Option<&'a str> {
    let anchor = format!("\"{field}\":");
    let start = line.find(&anchor)?;
    let rest = line[start + anchor.len()..].trim_start();
    let length = hala_text_json_value_length(rest)?;
    Some(rest[..length].trim())
}

fn hala_text_json_raw_field(line: &str, field: &str) -> Option<String> {
    hala_text_json_field_slice(line, field).map(|slice| slice.to_string())
}

fn hala_text_json_array_items(raw: &str) -> Vec<&str> {
    let mut values = Vec::new();
    let mut rest = match raw
        .strip_prefix('[')
        .and_then(|value| value.strip_suffix(']'))
    {
        Some(value) => value,
        None => return values,
    };

    loop {
        rest = rest.trim_start();
        if rest.is_empty() {
            break;
        }

        let Some(length) = hala_text_json_value_length(rest) else {
            break;
        };
        values.push(rest[..length].trim());
        rest = rest[length..].trim_start();
        if let Some(next) = rest.strip_prefix(',') {
            rest = next;
        } else {
            break;
        }
    }

    values
}

fn hala_text_json_string_array_field(line: &str, field: &str) -> Vec<String> {
    let mut values = Vec::new();
    let Some(raw) = hala_text_json_field_slice(line, field) else {
        return values;
    };

    for item in hala_text_json_array_items(raw) {
        if let Some((value, _)) = hala_text_json_parse_string(item) {
            values.push(value);
        }
    }

    values
}

fn hala_text_json_scalar_to_string(raw: &str) -> String {
    let trimmed = raw.trim();
    if trimmed.starts_with('"') {
        hala_text_json_parse_string(trimmed)
            .map(|(value, _)| value)
            .unwrap_or_default()
    } else {
        trimmed.to_string()
    }
}

fn hala_text_json_object_entries(raw: &str) -> Vec<(String, String)> {
    let mut entries = Vec::new();
    let mut rest = match raw
        .strip_prefix('{')
        .and_then(|value| value.strip_suffix('}'))
    {
        Some(value) => value,
        None => return entries,
    };

    loop {
        rest = rest.trim_start();
        if rest.is_empty() {
            break;
        }

        let Some((key, consumed)) = hala_text_json_parse_string(rest) else {
            break;
        };
        rest = rest[consumed..].trim_start();
        let Some(after_colon) = rest.strip_prefix(':') else {
            break;
        };
        rest = after_colon.trim_start();

        let Some(length) = hala_text_json_value_length(rest) else {
            break;
        };
        entries.push((key, hala_text_json_scalar_to_string(&rest[..length])));
        rest = rest[length..].trim_start();
        if let Some(next) = rest.strip_prefix(',') {
            rest = next;
        } else {
            break;
        }
    }

    entries
}

fn hala_text_json_object_string_set(raw: &str, field: &str) -> HashSet<String> {
    let mut values = HashSet::new();
    for item in hala_text_json_array_items(raw) {
        if let Some(value) = hala_text_json_string_field(item, field) {
            if !value.is_empty() {
                values.insert(value);
            }
        }
    }
    values
}

fn hala_text_json_u64_field(line: &str, field: &str) -> Option<u64> {
    hala_text_json_field_slice(line, field)?.parse::<u64>().ok()
}

fn hala_text_json_runtime_version_trace_field(
    line: &str,
    field: &str,
) -> Vec<HalaTextRuntimeVersionTraceEntry> {
    let mut traces = Vec::new();
    let Some(raw) = hala_text_json_field_slice(line, field) else {
        return traces;
    };

    for item in hala_text_json_array_items(raw) {
        traces.push(HalaTextRuntimeVersionTraceEntry {
            version: hala_text_json_string_field(item, "version").unwrap_or_default(),
            stage: hala_text_stage_from_str(
                &hala_text_json_string_field(item, "stage").unwrap_or_default(),
            ),
            change: hala_text_json_string_field(item, "change").unwrap_or_default(),
        });
    }

    traces
}

fn hala_text_json_runtime_diagnostics_field(
    line: &str,
    field: &str,
) -> Vec<HalaTextRuntimeDiagnosticRecord> {
    let mut diagnostics = Vec::new();
    let Some(raw) = hala_text_json_field_slice(line, field) else {
        return diagnostics;
    };

    for item in hala_text_json_array_items(raw) {
        let context_raw =
            hala_text_json_raw_field(item, "context").unwrap_or_else(|| "{}".to_string());
        diagnostics.push(HalaTextRuntimeDiagnosticRecord {
            code: hala_text_json_string_field(item, "code").unwrap_or_default(),
            severity: hala_text_diagnostic_severity_from_str(
                &hala_text_json_string_field(item, "severity").unwrap_or_default(),
            ),
            message: hala_text_json_string_field(item, "message").unwrap_or_default(),
            context: hala_text_json_object_entries(&context_raw)
                .into_iter()
                .map(|(key, value)| HalaTextRuntimeDiagnosticContextEntry { key, value })
                .collect(),
        });
    }

    diagnostics
}

fn hala_text_stage_from_str(value: &str) -> HalaTextStage {
    match value {
        "foundation_freeze" => HalaTextStage::FoundationFrozen,
        "first_usable_capability" => HalaTextStage::FirstUsableCapability,
        "cross_module_coordination" => HalaTextStage::CrossModuleCoordination,
        "performance_closure" => HalaTextStage::PerformanceClosure,
        _ => HalaTextStage::FoundationFrozen,
    }
}

fn hala_text_commitment_from_str(value: &str) -> HalaTextCommitmentLevel {
    match value {
        "public_mainline" => HalaTextCommitmentLevel::PublicMainline,
        _ => HalaTextCommitmentLevel::InternalValidation,
    }
}

fn hala_text_diagnostic_severity_from_str(value: &str) -> HalaTextDiagnosticSeverity {
    match value {
        "warning" => HalaTextDiagnosticSeverity::Warning,
        "error" => HalaTextDiagnosticSeverity::Error,
        _ => HalaTextDiagnosticSeverity::Info,
    }
}

fn hala_text_parse_jsonl_records<T, F>(text: &str, mut parse: F) -> Vec<T>
where
    F: FnMut(&str) -> T,
{
    text.lines()
        .map(str::trim)
        .filter(|line| !line.is_empty())
        .map(&mut parse)
        .collect()
}

fn hala_text_parse_corpus_catalog_entry(line: &str) -> HalaTextCorpusCatalogEntry {
    HalaTextCorpusCatalogEntry {
        corpus_id: hala_text_json_string_field(line, "corpus_id").unwrap_or_default(),
        display_name: hala_text_json_string_field(line, "display_name").unwrap_or_default(),
        asset_path: hala_text_json_string_field(line, "asset_path").unwrap_or_default(),
        format_kind: hala_text_json_string_field(line, "format_kind").unwrap_or_default(),
        encoding: hala_text_json_string_field(line, "encoding").unwrap_or_default(),
        commitment: hala_text_commitment_from_str(
            &hala_text_json_string_field(line, "commitment").unwrap_or_default(),
        ),
        language_hint: hala_text_json_string_field(line, "language_hint").unwrap_or_default(),
        scenario: hala_text_json_string_field(line, "scenario").unwrap_or_default(),
        source_type: hala_text_json_string_field(line, "source_type").unwrap_or_default(),
        workspace_object_kind: hala_text_json_string_field(line, "workspace_object_kind")
            .unwrap_or_default(),
        workflow_id: hala_text_json_string_field(line, "workflow_id").unwrap_or_default(),
        acceptance_case_id: hala_text_json_string_field(line, "acceptance_case_id")
            .unwrap_or_default(),
        project_space_family: hala_text_json_string_field(line, "project_space_family")
            .unwrap_or_default(),
        workflow_lanes: hala_text_json_string_array_field(line, "workflow_lanes"),
        acceptance_case_ids: hala_text_json_string_array_field(line, "acceptance_case_ids"),
        metadata_fields: hala_text_json_string_array_field(line, "metadata_fields"),
        status: hala_text_json_string_field(line, "status").unwrap_or_default(),
        integration_targets: hala_text_json_string_array_field(line, "integration_targets"),
        workspace_views: hala_text_json_string_array_field(line, "workspace_views"),
        reuse_targets: hala_text_json_string_array_field(line, "reuse_targets"),
        comparison_group: hala_text_json_string_field(line, "comparison_group").unwrap_or_default(),
        archive_policy: hala_text_json_string_field(line, "archive_policy").unwrap_or_default(),
        version_tag: hala_text_json_string_field(line, "version_tag").unwrap_or_default(),
        version_trace: hala_text_json_runtime_version_trace_field(line, "version_trace"),
        version_trace_count: hala_text_json_u64_field(line, "version_trace_count")
            .unwrap_or_default() as usize,
        diagnostic_trace_count: hala_text_json_u64_field(line, "diagnostic_trace_count")
            .unwrap_or_default() as usize,
        diagnostics: hala_text_json_runtime_diagnostics_field(line, "diagnostics"),
        raw_json: line.to_string(),
    }
}

fn hala_text_parse_literature_task(line: &str) -> HalaTextLiteratureParsingTask {
    HalaTextLiteratureParsingTask {
        task_id: hala_text_json_string_field(line, "task_id").unwrap_or_default(),
        title: hala_text_json_string_field(line, "title").unwrap_or_default(),
        scenario: hala_text_json_string_field(line, "scenario").unwrap_or_default(),
        primary_role: hala_text_json_string_field(line, "primary_role").unwrap_or_default(),
        input_object: hala_text_json_string_field(line, "input_object").unwrap_or_default(),
        output_object: hala_text_json_string_field(line, "output_object").unwrap_or_default(),
        workflow_id: hala_text_json_string_field(line, "workflow_id").unwrap_or_default(),
        acceptance_case_id: hala_text_json_string_field(line, "acceptance_case_id")
            .unwrap_or_default(),
        asset_path: hala_text_json_string_field(line, "asset_path").unwrap_or_default(),
        workspace_object_kind: hala_text_json_string_field(line, "workspace_object_kind")
            .unwrap_or_default(),
        commitment: hala_text_commitment_from_str(
            &hala_text_json_string_field(line, "commitment").unwrap_or_default(),
        ),
        input_corpus_ids: hala_text_json_string_array_field(line, "input_corpus_ids"),
        required_outputs: hala_text_json_string_array_field(line, "required_outputs"),
        workflow_lanes: hala_text_json_string_array_field(line, "workflow_lanes"),
        scheduler_lane: hala_text_json_string_field(line, "scheduler_lane").unwrap_or_default(),
        downstream_workflows: hala_text_json_string_array_field(line, "downstream_workflows"),
        template_ids: hala_text_json_string_array_field(line, "template_ids"),
        required_bridge_ids: hala_text_json_string_array_field(line, "required_bridge_ids"),
        acceptance_case_ids: hala_text_json_string_array_field(line, "acceptance_case_ids"),
        status: hala_text_json_string_field(line, "status").unwrap_or_default(),
        version_tag: hala_text_json_string_field(line, "version_tag").unwrap_or_default(),
        version_trace: hala_text_json_runtime_version_trace_field(line, "version_trace"),
        version_trace_count: hala_text_json_u64_field(line, "version_trace_count")
            .unwrap_or_default() as usize,
        diagnostic_trace_count: hala_text_json_u64_field(line, "diagnostic_trace_count")
            .unwrap_or_default() as usize,
        diagnostics: hala_text_json_runtime_diagnostics_field(line, "diagnostics"),
        raw_json: line.to_string(),
    }
}

fn hala_text_parse_term_alias_record(line: &str) -> HalaTextTermAliasRecord {
    HalaTextTermAliasRecord {
        term_id: hala_text_json_string_field(line, "term_id").unwrap_or_default(),
        canonical_name: hala_text_json_string_field(line, "canonical_name").unwrap_or_default(),
        primary_alias: hala_text_json_string_field(line, "primary_alias").unwrap_or_default(),
        domain: hala_text_json_string_field(line, "domain").unwrap_or_default(),
        definition: hala_text_json_string_field(line, "definition").unwrap_or_default(),
        aliases_json: hala_text_json_raw_field(line, "aliases").unwrap_or_else(|| "[]".to_string()),
        alias_descriptors_json: hala_text_json_raw_field(line, "alias_descriptors")
            .unwrap_or_else(|| "[]".to_string()),
        workspace_object_kind: hala_text_json_string_field(line, "workspace_object_kind")
            .unwrap_or_default(),
        provenance: hala_text_json_string_field(line, "provenance").unwrap_or_default(),
        asset_path: hala_text_json_string_field(line, "asset_path").unwrap_or_default(),
        revision: hala_text_json_string_field(line, "revision").unwrap_or_default(),
        owner_workflows: hala_text_json_string_array_field(line, "owner_workflows"),
        lineage_tags: hala_text_json_string_array_field(line, "lineage_tags"),
        diagnostic_labels: hala_text_json_string_array_field(line, "diagnostic_labels"),
        metadata_json: hala_text_json_raw_field(line, "metadata")
            .unwrap_or_else(|| "{}".to_string()),
        status: hala_text_json_string_field(line, "status").unwrap_or_default(),
        alias_count: hala_text_json_u64_field(line, "alias_count").unwrap_or_default() as usize,
        version_tag: hala_text_json_string_field(line, "version_tag").unwrap_or_default(),
        version_trace: hala_text_json_runtime_version_trace_field(line, "version_trace"),
        version_trace_count: hala_text_json_u64_field(line, "version_trace_count")
            .unwrap_or_default() as usize,
        diagnostic_trace_count: hala_text_json_u64_field(line, "diagnostic_trace_count")
            .unwrap_or_default() as usize,
        diagnostics: hala_text_json_runtime_diagnostics_field(line, "diagnostics"),
        raw_json: line.to_string(),
    }
}

fn hala_text_parse_entity_relation_sample(line: &str) -> HalaTextEntityRelationSample {
    HalaTextEntityRelationSample {
        sample_id: hala_text_json_string_field(line, "sample_id").unwrap_or_default(),
        scenario: hala_text_json_string_field(line, "scenario").unwrap_or_default(),
        source_corpus_id: hala_text_json_string_field(line, "source_corpus_id").unwrap_or_default(),
        text: hala_text_json_string_field(line, "text").unwrap_or_default(),
        head_term_id: hala_text_json_string_field(line, "head_term_id").unwrap_or_default(),
        tail_term_id: hala_text_json_string_field(line, "tail_term_id").unwrap_or_default(),
        relation_type: hala_text_json_string_field(line, "relation_type").unwrap_or_default(),
        evidence_text: hala_text_json_string_field(line, "evidence_text").unwrap_or_default(),
        asset_path: hala_text_json_string_field(line, "asset_path").unwrap_or_default(),
        workspace_object_kind: hala_text_json_string_field(line, "workspace_object_kind")
            .unwrap_or_default(),
        consumer_workflows: hala_text_json_string_array_field(line, "consumer_workflows"),
        entities_json: hala_text_json_raw_field(line, "entities")
            .unwrap_or_else(|| "[]".to_string()),
        relations_json: hala_text_json_raw_field(line, "relations")
            .unwrap_or_else(|| "[]".to_string()),
        entity_ids: hala_text_json_string_array_field(line, "entity_ids"),
        relation_ids: hala_text_json_string_array_field(line, "relation_ids"),
        entity_count: hala_text_json_u64_field(line, "entity_count").unwrap_or_default() as usize,
        relation_count: hala_text_json_u64_field(line, "relation_count").unwrap_or_default()
            as usize,
        version_tag: hala_text_json_string_field(line, "version_tag").unwrap_or_default(),
        version_trace: hala_text_json_runtime_version_trace_field(line, "version_trace"),
        version_trace_count: hala_text_json_u64_field(line, "version_trace_count")
            .unwrap_or_default() as usize,
        diagnostic_trace_count: hala_text_json_u64_field(line, "diagnostic_trace_count")
            .unwrap_or_default() as usize,
        diagnostics: hala_text_json_runtime_diagnostics_field(line, "diagnostics"),
        raw_json: line.to_string(),
    }
}

pub fn hala_text_corpus_catalog() -> &'static [HalaTextCorpusCatalogEntry] {
    HALA_TEXT_RUNTIME_CORPUS_CATALOG
        .get_or_init(|| {
            hala_text_parse_jsonl_records(
                HALA_TEXT_CORPUS_CATALOG_JSONL,
                hala_text_parse_corpus_catalog_entry,
            )
        })
        .as_slice()
}

pub fn hala_text_literature_parsing_task_sheet() -> &'static [HalaTextLiteratureParsingTask] {
    HALA_TEXT_RUNTIME_LITERATURE_TASKS
        .get_or_init(|| {
            hala_text_parse_jsonl_records(
                HALA_TEXT_LITERATURE_TASKS_JSONL,
                hala_text_parse_literature_task,
            )
        })
        .as_slice()
}

pub fn hala_text_term_alias_glossary() -> &'static [HalaTextTermAliasRecord] {
    HALA_TEXT_RUNTIME_TERM_GLOSSARY
        .get_or_init(|| {
            hala_text_parse_jsonl_records(
                HALA_TEXT_TERM_ALIAS_JSONL,
                hala_text_parse_term_alias_record,
            )
        })
        .as_slice()
}

pub fn hala_text_entity_relation_sample_set() -> &'static [HalaTextEntityRelationSample] {
    HALA_TEXT_RUNTIME_RELATION_SAMPLES
        .get_or_init(|| {
            hala_text_parse_jsonl_records(
                HALA_TEXT_ENTITY_RELATION_JSONL,
                hala_text_parse_entity_relation_sample,
            )
        })
        .as_slice()
}

fn hala_text_subword_vocab_add_piece(vocab: &mut Vec<String>, piece: &str) {
    if piece.is_empty() || vocab.iter().any(|item| item == piece) {
        return;
    }
    vocab.push(piece.to_string());
}

fn hala_text_subword_vocab_add_token(vocab: &mut Vec<String>, token: &str) {
    if token.is_empty() {
        return;
    }

    hala_text_subword_vocab_add_piece(vocab, token);
    if token.len() <= 4 {
        return;
    }

    for piece_length in 3..=usize::min(6, token.len() - 1) {
        hala_text_subword_vocab_add_piece(vocab, &token[..piece_length]);
        hala_text_subword_vocab_add_piece(vocab, &token[token.len() - piece_length..]);
    }
}

fn hala_text_subword_vocab_collect_text(vocab: &mut Vec<String>, text: &str) {
    let mut token = String::new();

    for ch in text.chars() {
        if ch.is_ascii_alphanumeric() {
            token.push(ch.to_ascii_lowercase());
        } else if hala_text_subword_is_delimiter(ch) && !token.is_empty() {
            continue;
        } else if !token.is_empty() {
            hala_text_subword_vocab_add_token(vocab, &token);
            token.clear();
        }
    }

    if !token.is_empty() {
        hala_text_subword_vocab_add_token(vocab, &token);
    }
}

fn hala_text_runtime_subword_vocabulary() -> &'static [String] {
    HALA_TEXT_RUNTIME_SUBWORD_VOCABULARY
        .get_or_init(|| {
            let mut vocabulary = Vec::new();

            for line in HALA_TEXT_SUBWORD_TERM_ALIAS_JSONL
                .lines()
                .map(str::trim)
                .filter(|line| !line.is_empty())
            {
                for field in ["canonical_name", "primary_alias", "domain"] {
                    if let Some(value) = hala_text_json_string_field(line, field) {
                        hala_text_subword_vocab_collect_text(&mut vocabulary, &value);
                    }
                }
            }

            for line in HALA_TEXT_SUBWORD_TASK_SHEET_JSONL
                .lines()
                .map(str::trim)
                .filter(|line| !line.is_empty())
            {
                for field in ["title", "input_object", "output_object"] {
                    if let Some(value) = hala_text_json_string_field(line, field) {
                        hala_text_subword_vocab_collect_text(&mut vocabulary, &value);
                    }
                }
                for value in hala_text_json_string_array_field(line, "required_outputs") {
                    hala_text_subword_vocab_collect_text(&mut vocabulary, &value);
                }
            }

            vocabulary
        })
        .as_slice()
}

fn hala_text_normalize_subword_surface(surface: &str) -> Option<(String, Vec<usize>)> {
    let mut normalized = String::new();
    let mut mapping = Vec::new();

    for (index, ch) in surface.char_indices() {
        if !ch.is_ascii() {
            return None;
        }
        if ch.is_ascii_alphanumeric() {
            normalized.push(ch.to_ascii_lowercase());
            mapping.push(index);
        } else if hala_text_subword_is_delimiter(ch) {
            continue;
        }
    }

    if normalized.is_empty() {
        None
    } else {
        Some((normalized, mapping))
    }
}

fn hala_text_subword_longest_match(vocab: &[String], normalized: &str, start: usize) -> usize {
    let mut best_length = 0usize;

    for piece in vocab {
        let piece_length = piece.len();
        if piece_length <= best_length || start + piece_length > normalized.len() {
            continue;
        }
        if normalized[start..].starts_with(piece) {
            best_length = piece_length;
        }
    }

    best_length
}

fn hala_text_subword_emit_piece(
    tokenization: &mut HalaTextSubwordTokenization,
    lexical_ordinal: u32,
    kind: HalaTextSubwordPieceKind,
    rule_id: &str,
    surface: &str,
    byte_offset: u64,
) {
    let byte_length = surface.len();

    tokenization.max_subword_bytes = tokenization.max_subword_bytes.max(byte_length);
    hala_text_runtime_record_rule(&mut tokenization.rules_seen, rule_id);
    tokenization.pieces.push(HalaTextRuntimeSubwordPiece {
        ordinal: tokenization.pieces.len() as u32,
        lexical_ordinal,
        kind,
        byte_offset,
        byte_length: byte_length as u64,
        rule_id: rule_id.to_string(),
        surface: surface.to_string(),
    });
}

fn hala_text_subword_emit_fallback(
    tokenization: &mut HalaTextSubwordTokenization,
    token: &HalaTextRuntimeLexicalToken,
) -> usize {
    let mut local_piece_count = 0usize;
    let mut byte_offset = token.byte_offset;

    for ch in token.surface.chars() {
        let surface = ch.to_string();
        hala_text_subword_emit_piece(
            tokenization,
            token.ordinal,
            HalaTextSubwordPieceKind::Fallback,
            "subword.codepoint_fallback",
            &surface,
            byte_offset,
        );
        byte_offset += surface.len() as u64;
        local_piece_count += 1;
    }

    local_piece_count
}

pub fn hala_text_subword_tokenize(utf8_text: &str) -> HalaTextSubwordTokenization {
    hala_text_subword_tokenize_utf8(utf8_text, HALA_TEXT_RUNTIME_LEXICAL_DEFAULT_DOCUMENT_ID)
}

pub fn hala_text_subword_tokenize_utf8(
    utf8_text: &str,
    document_id: &str,
) -> HalaTextSubwordTokenization {
    let document_id = if document_id.is_empty() {
        HALA_TEXT_RUNTIME_LEXICAL_DEFAULT_DOCUMENT_ID
    } else {
        document_id
    };
    let lexical_trace = hala_text_rule_lexical_trace_utf8(utf8_text, document_id);
    let vocabulary = hala_text_runtime_subword_vocabulary();
    let mut rules_seen = Vec::new();

    for rule_id in &lexical_trace.rules_seen {
        hala_text_runtime_record_rule(&mut rules_seen, rule_id);
    }

    let mut tokenization = HalaTextSubwordTokenization {
        benchmark_id: format!("{document_id}.subword_benchmark"),
        document_id: document_id.to_string(),
        workflow_lane: HALA_TEXT_RUNTIME_LEXICAL_WORKFLOW_LANE.to_string(),
        benchmark_label: HALA_TEXT_SUBWORD_BENCHMARK_LABEL.to_string(),
        promotion_target: HALA_TEXT_SUBWORD_PROMOTION_TARGET.to_string(),
        vocabulary_source: HALA_TEXT_SUBWORD_VOCABULARY_SOURCE.to_string(),
        rules_seen,
        pieces: Vec::new(),
        vocabulary_size: vocabulary.len(),
        lexical_token_count: lexical_trace.token_count,
        eligible_token_count: 0,
        whole_token_count: 0,
        split_token_count: 0,
        fallback_token_count: 0,
        subword_count: 0,
        max_subword_bytes: 0,
        mean_subwords_per_token: 0.0,
        coverage_ratio: 0.0,
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG.to_string(),
        diagnostics: Vec::new(),
    };

    for token in &lexical_trace.tokens {
        if token.kind != HalaTextLexicalTokenKind::Word
            && token.kind != HalaTextLexicalTokenKind::Number
        {
            continue;
        }

        tokenization.eligible_token_count += 1;
        let mut local_piece_count = 0usize;
        let mut used_fallback = false;

        if token.kind == HalaTextLexicalTokenKind::Number {
            hala_text_subword_emit_piece(
                &mut tokenization,
                token.ordinal,
                HalaTextSubwordPieceKind::Number,
                "subword.number",
                &token.surface,
                token.byte_offset,
            );
            local_piece_count = 1;
        } else if token.surface.chars().any(|ch| !ch.is_ascii()) {
            used_fallback = true;
            local_piece_count = hala_text_subword_emit_fallback(&mut tokenization, token);
        } else if let Some((normalized, mapping)) =
            hala_text_normalize_subword_surface(&token.surface)
        {
            if vocabulary.iter().any(|piece| piece == &normalized) {
                hala_text_subword_emit_piece(
                    &mut tokenization,
                    token.ordinal,
                    HalaTextSubwordPieceKind::Whole,
                    "subword.whole",
                    &token.surface,
                    token.byte_offset,
                );
                local_piece_count = 1;
            } else {
                let mut start = 0usize;
                while start < normalized.len() {
                    let match_length =
                        hala_text_subword_longest_match(vocabulary, &normalized, start);
                    if match_length > 0 {
                        let end = start + match_length;
                        let original_start = mapping[start];
                        let original_end = mapping[end - 1] + 1;
                        let (kind, rule_id) = if start == 0 {
                            (HalaTextSubwordPieceKind::Prefix, "subword.prefix")
                        } else if end == normalized.len() {
                            (HalaTextSubwordPieceKind::Suffix, "subword.suffix")
                        } else {
                            (HalaTextSubwordPieceKind::Infix, "subword.infix")
                        };
                        hala_text_subword_emit_piece(
                            &mut tokenization,
                            token.ordinal,
                            kind,
                            rule_id,
                            &token.surface[original_start..original_end],
                            token.byte_offset + original_start as u64,
                        );
                        start = end;
                    } else {
                        used_fallback = true;
                        let original_start = mapping[start];
                        let next_char = token.surface[original_start..]
                            .chars()
                            .next()
                            .expect("ASCII lexical token must expose a codepoint");
                        let original_end = original_start + next_char.len_utf8();
                        hala_text_subword_emit_piece(
                            &mut tokenization,
                            token.ordinal,
                            HalaTextSubwordPieceKind::Fallback,
                            "subword.codepoint_fallback",
                            &token.surface[original_start..original_end],
                            token.byte_offset + original_start as u64,
                        );
                        start += 1;
                    }
                    local_piece_count += 1;
                }
            }
        } else {
            used_fallback = true;
            local_piece_count = hala_text_subword_emit_fallback(&mut tokenization, token);
        }

        if local_piece_count == 1 && !used_fallback {
            tokenization.whole_token_count += 1;
        } else if local_piece_count > 1 {
            tokenization.split_token_count += 1;
        }
        if used_fallback {
            tokenization.fallback_token_count += 1;
        }
    }

    tokenization.subword_count = tokenization.pieces.len();
    if tokenization.eligible_token_count == 0 {
        tokenization
            .diagnostics
            .push(hala_text_runtime_subword_diagnostic(
                "HALA_TEXT_SUBWORD_NO_ELIGIBLE_TOKENS",
                HalaTextDiagnosticSeverity::Warning,
                "Subword benchmark found no lexical word or number tokens",
                &[("document_id", tokenization.document_id.clone())],
            ));
    } else {
        tokenization.mean_subwords_per_token =
            tokenization.subword_count as f64 / tokenization.eligible_token_count as f64;
        tokenization.coverage_ratio = (tokenization.eligible_token_count
            - tokenization.fallback_token_count) as f64
            / tokenization.eligible_token_count as f64;
    }

    if tokenization.fallback_token_count > 0 {
        tokenization
            .diagnostics
            .push(hala_text_runtime_subword_diagnostic(
                "HALA_TEXT_SUBWORD_FALLBACK_USED",
                HalaTextDiagnosticSeverity::Warning,
                "Subword benchmark used codepoint fallback for uncovered lexical tokens",
                &[("document_id", tokenization.document_id.clone())],
            ));
    }
    tokenization
        .diagnostics
        .push(hala_text_runtime_subword_diagnostic(
            "HALA_TEXT_SUBWORD_READY",
            HalaTextDiagnosticSeverity::Info,
            HALA_TEXT_SUBWORD_READY_MESSAGE,
            &[("document_id", tokenization.document_id.clone())],
        ));

    tokenization
}

pub const CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_RULES: [&str; 4] = [
    "word.ascii",
    "punct.ascii",
    "separator.space",
    "separator.newline",
];

pub const CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT:
    [HalaTextDiagnosticContextEntry; 2] = [
    HalaTextDiagnosticContextEntry {
        key: "document_id",
        value: "corpus.research.review.v1",
    },
    HalaTextDiagnosticContextEntry {
        key: "status",
        value: "public",
    },
];

pub const CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_DIAGNOSTICS: [HalaTextDiagnosticRecord; 1] =
    [HalaTextDiagnosticRecord {
        code: "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
        severity: HalaTextDiagnosticSeverity::Info,
        message: HALA_TEXT_LEXICAL_TRACE_SAMPLE_MESSAGE,
        context: &CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT,
    }];

pub const CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_VERSION_TRACE: [HalaTextVersionTraceEntry; 1] =
    [HalaTextVersionTraceEntry {
        version: "v1",
        stage: HalaTextStage::FoundationFrozen,
        change: "freeze lexical trace preview for corpus.research.review.v1",
    }];

pub const CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_TOKENS: [HalaTextLexicalToken; 12] = [
    HalaTextLexicalToken {
        ordinal: 0,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 0,
        byte_length: 5,
        line: 1,
        column: 1,
        rule_id: "word.ascii",
        surface: "Title",
    },
    HalaTextLexicalToken {
        ordinal: 1,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 5,
        byte_length: 1,
        line: 1,
        column: 6,
        rule_id: "punct.ascii",
        surface: ":",
    },
    HalaTextLexicalToken {
        ordinal: 2,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 6,
        byte_length: 1,
        line: 1,
        column: 7,
        rule_id: "separator.space",
        surface: " ",
    },
    HalaTextLexicalToken {
        ordinal: 3,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 7,
        byte_length: 9,
        line: 1,
        column: 8,
        rule_id: "word.ascii",
        surface: "Retrieval",
    },
    HalaTextLexicalToken {
        ordinal: 4,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 16,
        byte_length: 1,
        line: 1,
        column: 17,
        rule_id: "separator.space",
        surface: " ",
    },
    HalaTextLexicalToken {
        ordinal: 5,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 17,
        byte_length: 9,
        line: 1,
        column: 18,
        rule_id: "word.ascii",
        surface: "Baselines",
    },
    HalaTextLexicalToken {
        ordinal: 6,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 26,
        byte_length: 1,
        line: 1,
        column: 27,
        rule_id: "separator.space",
        surface: " ",
    },
    HalaTextLexicalToken {
        ordinal: 7,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 27,
        byte_length: 3,
        line: 1,
        column: 28,
        rule_id: "word.ascii",
        surface: "For",
    },
    HalaTextLexicalToken {
        ordinal: 8,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 30,
        byte_length: 1,
        line: 1,
        column: 31,
        rule_id: "separator.space",
        surface: " ",
    },
    HalaTextLexicalToken {
        ordinal: 9,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 31,
        byte_length: 10,
        line: 1,
        column: 32,
        rule_id: "word.ascii",
        surface: "Structured",
    },
    HalaTextLexicalToken {
        ordinal: 10,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 41,
        byte_length: 1,
        line: 1,
        column: 42,
        rule_id: "separator.space",
        surface: " ",
    },
    HalaTextLexicalToken {
        ordinal: 11,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 42,
        byte_length: 10,
        line: 1,
        column: 43,
        rule_id: "word.ascii",
        surface: "Literature",
    },
];

pub const CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE: HalaTextLexicalTraceSampleEntry =
    HalaTextLexicalTraceSampleEntry {
        trace_id: "corpus.research.review.v1.lexical_trace",
        document_id: "corpus.research.review.v1",
        asset_path: "rsrc/hala-text/corpora/research_review_utf8.txt",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_lane: "terminology_and_structure_parsing",
        benchmark_label: HALA_TEXT_LEXICAL_TRACE_BENCHMARK_LABEL,
        promotion_target: HALA_TEXT_LEXICAL_TRACE_PROMOTION_TARGET,
        rules_seen: &CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_RULES,
        tokens: &CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_TOKENS,
        token_preview_count: 12,
        token_count: 143,
        word_count: 67,
        number_count: 0,
        punctuation_count: 11,
        symbol_count: 0,
        separator_count: 65,
        line_count: 7,
        max_token_bytes: 17,
        status: "public",
        version_tag: HALA_TEXT_LEXICAL_TRACE_VERSION_TAG,
        version_trace: &CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_VERSION_TRACE,
        diagnostics: &CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE_DIAGNOSTICS,
    };

pub const CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_RULES: [&str; 4] = [
    "word.ascii",
    "punct.ascii",
    "separator.newline",
    "separator.space",
];

pub const CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT:
    [HalaTextDiagnosticContextEntry; 2] = [
    HalaTextDiagnosticContextEntry {
        key: "document_id",
        value: "corpus.enterprise.kb.v1",
    },
    HalaTextDiagnosticContextEntry {
        key: "status",
        value: "public",
    },
];

pub const CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_DIAGNOSTICS: [HalaTextDiagnosticRecord; 1] =
    [HalaTextDiagnosticRecord {
        code: "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
        severity: HalaTextDiagnosticSeverity::Info,
        message: HALA_TEXT_LEXICAL_TRACE_SAMPLE_MESSAGE,
        context: &CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT,
    }];

pub const CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_VERSION_TRACE: [HalaTextVersionTraceEntry; 1] =
    [HalaTextVersionTraceEntry {
        version: "v1",
        stage: HalaTextStage::FoundationFrozen,
        change: "freeze lexical trace preview for corpus.enterprise.kb.v1",
    }];

pub const CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_TOKENS: [HalaTextLexicalToken; 12] = [
    HalaTextLexicalToken {
        ordinal: 0,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 0,
        byte_length: 6,
        line: 1,
        column: 1,
        rule_id: "word.ascii",
        surface: "doc_id",
    },
    HalaTextLexicalToken {
        ordinal: 1,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 6,
        byte_length: 1,
        line: 1,
        column: 7,
        rule_id: "punct.ascii",
        surface: ",",
    },
    HalaTextLexicalToken {
        ordinal: 2,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 7,
        byte_length: 5,
        line: 1,
        column: 8,
        rule_id: "word.ascii",
        surface: "title",
    },
    HalaTextLexicalToken {
        ordinal: 3,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 12,
        byte_length: 1,
        line: 1,
        column: 13,
        rule_id: "punct.ascii",
        surface: ",",
    },
    HalaTextLexicalToken {
        ordinal: 4,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 13,
        byte_length: 4,
        line: 1,
        column: 14,
        rule_id: "word.ascii",
        surface: "term",
    },
    HalaTextLexicalToken {
        ordinal: 5,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 17,
        byte_length: 1,
        line: 1,
        column: 18,
        rule_id: "punct.ascii",
        surface: ",",
    },
    HalaTextLexicalToken {
        ordinal: 6,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 18,
        byte_length: 5,
        line: 1,
        column: 19,
        rule_id: "word.ascii",
        surface: "alias",
    },
    HalaTextLexicalToken {
        ordinal: 7,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 23,
        byte_length: 1,
        line: 1,
        column: 24,
        rule_id: "punct.ascii",
        surface: ",",
    },
    HalaTextLexicalToken {
        ordinal: 8,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 24,
        byte_length: 10,
        line: 1,
        column: 25,
        rule_id: "word.ascii",
        surface: "department",
    },
    HalaTextLexicalToken {
        ordinal: 9,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 34,
        byte_length: 1,
        line: 1,
        column: 35,
        rule_id: "separator.newline",
        surface: "\n",
    },
    HalaTextLexicalToken {
        ordinal: 10,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 35,
        byte_length: 6,
        line: 2,
        column: 1,
        rule_id: "word.ascii",
        surface: "kb-001",
    },
    HalaTextLexicalToken {
        ordinal: 11,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 41,
        byte_length: 1,
        line: 2,
        column: 7,
        rule_id: "punct.ascii",
        surface: ",",
    },
];

pub const CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE: HalaTextLexicalTraceSampleEntry =
    HalaTextLexicalTraceSampleEntry {
        trace_id: "corpus.enterprise.kb.v1.lexical_trace",
        document_id: "corpus.enterprise.kb.v1",
        asset_path: "rsrc/hala-text/corpora/enterprise_kb.csv",
        scenario: "enterprise_knowledge_base_construction",
        workflow_lane: "semantic_modeling_and_knowledge_extraction",
        benchmark_label: HALA_TEXT_LEXICAL_TRACE_BENCHMARK_LABEL,
        promotion_target: HALA_TEXT_LEXICAL_TRACE_PROMOTION_TARGET,
        rules_seen: &CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_RULES,
        tokens: &CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_TOKENS,
        token_preview_count: 12,
        token_count: 64,
        word_count: 32,
        number_count: 0,
        punctuation_count: 16,
        symbol_count: 0,
        separator_count: 16,
        line_count: 4,
        max_token_bytes: 13,
        status: "public",
        version_tag: HALA_TEXT_LEXICAL_TRACE_VERSION_TAG,
        version_trace: &CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_VERSION_TRACE,
        diagnostics: &CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE_DIAGNOSTICS,
    };

pub const CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_RULES: [&str; 4] = [
    "punct.ascii",
    "word.ascii",
    "separator.space",
    "separator.newline",
];

pub const CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT:
    [HalaTextDiagnosticContextEntry; 2] = [
    HalaTextDiagnosticContextEntry {
        key: "document_id",
        value: "corpus.paper.sections.v1",
    },
    HalaTextDiagnosticContextEntry {
        key: "status",
        value: "public",
    },
];

pub const CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_DIAGNOSTICS: [HalaTextDiagnosticRecord; 1] =
    [HalaTextDiagnosticRecord {
        code: "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
        severity: HalaTextDiagnosticSeverity::Info,
        message: HALA_TEXT_LEXICAL_TRACE_SAMPLE_MESSAGE,
        context: &CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT,
    }];

pub const CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_VERSION_TRACE: [HalaTextVersionTraceEntry; 1] =
    [HalaTextVersionTraceEntry {
        version: "v1",
        stage: HalaTextStage::FoundationFrozen,
        change: "freeze lexical trace preview for corpus.paper.sections.v1",
    }];

pub const CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_TOKENS: [HalaTextLexicalToken; 12] = [
    HalaTextLexicalToken {
        ordinal: 0,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 0,
        byte_length: 1,
        line: 1,
        column: 1,
        rule_id: "punct.ascii",
        surface: "{",
    },
    HalaTextLexicalToken {
        ordinal: 1,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 1,
        byte_length: 1,
        line: 1,
        column: 2,
        rule_id: "punct.ascii",
        surface: "\"",
    },
    HalaTextLexicalToken {
        ordinal: 2,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 2,
        byte_length: 8,
        line: 1,
        column: 3,
        rule_id: "word.ascii",
        surface: "paper_id",
    },
    HalaTextLexicalToken {
        ordinal: 3,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 10,
        byte_length: 1,
        line: 1,
        column: 11,
        rule_id: "punct.ascii",
        surface: "\"",
    },
    HalaTextLexicalToken {
        ordinal: 4,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 11,
        byte_length: 1,
        line: 1,
        column: 12,
        rule_id: "punct.ascii",
        surface: ":",
    },
    HalaTextLexicalToken {
        ordinal: 5,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 12,
        byte_length: 1,
        line: 1,
        column: 13,
        rule_id: "punct.ascii",
        surface: "\"",
    },
    HalaTextLexicalToken {
        ordinal: 6,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 13,
        byte_length: 9,
        line: 1,
        column: 14,
        rule_id: "word.ascii",
        surface: "paper-001",
    },
    HalaTextLexicalToken {
        ordinal: 7,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 22,
        byte_length: 1,
        line: 1,
        column: 23,
        rule_id: "punct.ascii",
        surface: "\"",
    },
    HalaTextLexicalToken {
        ordinal: 8,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 23,
        byte_length: 1,
        line: 1,
        column: 24,
        rule_id: "punct.ascii",
        surface: ",",
    },
    HalaTextLexicalToken {
        ordinal: 9,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 24,
        byte_length: 1,
        line: 1,
        column: 25,
        rule_id: "punct.ascii",
        surface: "\"",
    },
    HalaTextLexicalToken {
        ordinal: 10,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 25,
        byte_length: 7,
        line: 1,
        column: 26,
        rule_id: "word.ascii",
        surface: "section",
    },
    HalaTextLexicalToken {
        ordinal: 11,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 32,
        byte_length: 1,
        line: 1,
        column: 33,
        rule_id: "punct.ascii",
        surface: "\"",
    },
];

pub const CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE: HalaTextLexicalTraceSampleEntry =
    HalaTextLexicalTraceSampleEntry {
        trace_id: "corpus.paper.sections.v1.lexical_trace",
        document_id: "corpus.paper.sections.v1",
        asset_path: "rsrc/hala-text/corpora/paper_sections.jsonl",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_lane: "semantic_modeling_and_knowledge_extraction",
        benchmark_label: HALA_TEXT_LEXICAL_TRACE_BENCHMARK_LABEL,
        promotion_target: HALA_TEXT_LEXICAL_TRACE_PROMOTION_TARGET,
        rules_seen: &CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_RULES,
        tokens: &CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_TOKENS,
        token_preview_count: 12,
        token_count: 148,
        word_count: 50,
        number_count: 0,
        punctuation_count: 63,
        symbol_count: 0,
        separator_count: 35,
        line_count: 3,
        max_token_bytes: 13,
        status: "public",
        version_tag: HALA_TEXT_LEXICAL_TRACE_VERSION_TAG,
        version_trace: &CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_VERSION_TRACE,
        diagnostics: &CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE_DIAGNOSTICS,
    };

pub const CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_RULES: [&str; 6] = [
    "symbol.ascii",
    "punct.ascii",
    "word.ascii",
    "separator.space",
    "number.ascii",
    "separator.newline",
];

pub const CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT:
    [HalaTextDiagnosticContextEntry; 2] = [
    HalaTextDiagnosticContextEntry {
        key: "document_id",
        value: "corpus.jats.metadata.v1",
    },
    HalaTextDiagnosticContextEntry {
        key: "status",
        value: "internal_validation",
    },
];

pub const CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_DIAGNOSTICS: [HalaTextDiagnosticRecord; 1] =
    [HalaTextDiagnosticRecord {
        code: "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
        severity: HalaTextDiagnosticSeverity::Warning,
        message: HALA_TEXT_LEXICAL_TRACE_SAMPLE_MESSAGE,
        context: &CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT,
    }];

pub const CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_VERSION_TRACE: [HalaTextVersionTraceEntry; 1] =
    [HalaTextVersionTraceEntry {
        version: "v1",
        stage: HalaTextStage::FoundationFrozen,
        change: "freeze lexical trace preview for corpus.jats.metadata.v1",
    }];

pub const CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_TOKENS: [HalaTextLexicalToken; 12] = [
    HalaTextLexicalToken {
        ordinal: 0,
        kind: HalaTextLexicalTokenKind::Symbol,
        byte_offset: 0,
        byte_length: 1,
        line: 1,
        column: 1,
        rule_id: "symbol.ascii",
        surface: "<",
    },
    HalaTextLexicalToken {
        ordinal: 1,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 1,
        byte_length: 1,
        line: 1,
        column: 2,
        rule_id: "punct.ascii",
        surface: "?",
    },
    HalaTextLexicalToken {
        ordinal: 2,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 2,
        byte_length: 3,
        line: 1,
        column: 3,
        rule_id: "word.ascii",
        surface: "xml",
    },
    HalaTextLexicalToken {
        ordinal: 3,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 5,
        byte_length: 1,
        line: 1,
        column: 6,
        rule_id: "separator.space",
        surface: " ",
    },
    HalaTextLexicalToken {
        ordinal: 4,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 6,
        byte_length: 7,
        line: 1,
        column: 7,
        rule_id: "word.ascii",
        surface: "version",
    },
    HalaTextLexicalToken {
        ordinal: 5,
        kind: HalaTextLexicalTokenKind::Symbol,
        byte_offset: 13,
        byte_length: 1,
        line: 1,
        column: 14,
        rule_id: "symbol.ascii",
        surface: "=",
    },
    HalaTextLexicalToken {
        ordinal: 6,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 14,
        byte_length: 1,
        line: 1,
        column: 15,
        rule_id: "punct.ascii",
        surface: "\"",
    },
    HalaTextLexicalToken {
        ordinal: 7,
        kind: HalaTextLexicalTokenKind::Number,
        byte_offset: 15,
        byte_length: 3,
        line: 1,
        column: 16,
        rule_id: "number.ascii",
        surface: "1.0",
    },
    HalaTextLexicalToken {
        ordinal: 8,
        kind: HalaTextLexicalTokenKind::Punctuation,
        byte_offset: 18,
        byte_length: 1,
        line: 1,
        column: 19,
        rule_id: "punct.ascii",
        surface: "\"",
    },
    HalaTextLexicalToken {
        ordinal: 9,
        kind: HalaTextLexicalTokenKind::Separator,
        byte_offset: 19,
        byte_length: 1,
        line: 1,
        column: 20,
        rule_id: "separator.space",
        surface: " ",
    },
    HalaTextLexicalToken {
        ordinal: 10,
        kind: HalaTextLexicalTokenKind::Word,
        byte_offset: 20,
        byte_length: 8,
        line: 1,
        column: 21,
        rule_id: "word.ascii",
        surface: "encoding",
    },
    HalaTextLexicalToken {
        ordinal: 11,
        kind: HalaTextLexicalTokenKind::Symbol,
        byte_offset: 28,
        byte_length: 1,
        line: 1,
        column: 29,
        rule_id: "symbol.ascii",
        surface: "=",
    },
];

pub const CORPUS_JATS_METADATA_V1_LEXICAL_TRACE: HalaTextLexicalTraceSampleEntry =
    HalaTextLexicalTraceSampleEntry {
        trace_id: "corpus.jats.metadata.v1.lexical_trace",
        document_id: "corpus.jats.metadata.v1",
        asset_path: "rsrc/hala-text/corpora/jats_metadata.xml",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_lane: "terminology_and_structure_parsing",
        benchmark_label: HALA_TEXT_LEXICAL_TRACE_BENCHMARK_LABEL,
        promotion_target: HALA_TEXT_LEXICAL_TRACE_PROMOTION_TARGET,
        rules_seen: &CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_RULES,
        tokens: &CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_TOKENS,
        token_preview_count: 12,
        token_count: 295,
        word_count: 85,
        number_count: 4,
        punctuation_count: 18,
        symbol_count: 102,
        separator_count: 86,
        line_count: 29,
        max_token_bytes: 21,
        status: "internal_validation",
        version_tag: HALA_TEXT_LEXICAL_TRACE_VERSION_TAG,
        version_trace: &CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_VERSION_TRACE,
        diagnostics: &CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_DIAGNOSTICS,
    };

pub const CORPUS_TEI_METADATA_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT:
    [HalaTextDiagnosticContextEntry; 2] = [
    HalaTextDiagnosticContextEntry {
        key: "document_id",
        value: "corpus.tei.metadata.v1",
    },
    HalaTextDiagnosticContextEntry {
        key: "status",
        value: "internal_validation",
    },
];

pub const CORPUS_TEI_METADATA_V1_LEXICAL_TRACE_DIAGNOSTICS: [HalaTextDiagnosticRecord; 1] =
    [HalaTextDiagnosticRecord {
        code: "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
        severity: HalaTextDiagnosticSeverity::Warning,
        message: HALA_TEXT_LEXICAL_TRACE_SAMPLE_MESSAGE,
        context: &CORPUS_TEI_METADATA_V1_LEXICAL_TRACE_DIAGNOSTIC_CONTEXT,
    }];

pub const CORPUS_TEI_METADATA_V1_LEXICAL_TRACE_VERSION_TRACE: [HalaTextVersionTraceEntry; 1] =
    [HalaTextVersionTraceEntry {
        version: "v1",
        stage: HalaTextStage::FoundationFrozen,
        change: "freeze lexical trace preview for corpus.tei.metadata.v1",
    }];

pub const CORPUS_TEI_METADATA_V1_LEXICAL_TRACE: HalaTextLexicalTraceSampleEntry =
    HalaTextLexicalTraceSampleEntry {
        trace_id: "corpus.tei.metadata.v1.lexical_trace",
        document_id: "corpus.tei.metadata.v1",
        asset_path: "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        scenario: "scientific_literature_review_and_citation_analysis",
        workflow_lane: "terminology_and_structure_parsing",
        benchmark_label: HALA_TEXT_LEXICAL_TRACE_BENCHMARK_LABEL,
        promotion_target: HALA_TEXT_LEXICAL_TRACE_PROMOTION_TARGET,
        rules_seen: &CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_RULES,
        tokens: &CORPUS_JATS_METADATA_V1_LEXICAL_TRACE_TOKENS,
        token_preview_count: 12,
        token_count: 307,
        word_count: 93,
        number_count: 5,
        punctuation_count: 25,
        symbol_count: 94,
        separator_count: 90,
        line_count: 26,
        max_token_bytes: 21,
        status: "internal_validation",
        version_tag: HALA_TEXT_LEXICAL_TRACE_VERSION_TAG,
        version_trace: &CORPUS_TEI_METADATA_V1_LEXICAL_TRACE_VERSION_TRACE,
        diagnostics: &CORPUS_TEI_METADATA_V1_LEXICAL_TRACE_DIAGNOSTICS,
    };

pub const HALA_TEXT_PACKET_LEXICAL_TRACE_SAMPLES: [HalaTextLexicalTraceSampleEntry; 4] = [
    CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE,
    CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE,
    CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE,
    CORPUS_JATS_METADATA_V1_LEXICAL_TRACE,
];

pub const HALA_TEXT_PACKET_LEXICAL_TRACE_IDS: [&str; 4] = [
    "corpus.research.review.v1.lexical_trace",
    "corpus.enterprise.kb.v1.lexical_trace",
    "corpus.paper.sections.v1.lexical_trace",
    "corpus.jats.metadata.v1.lexical_trace",
];

pub const HALA_TEXT_SUPPLEMENTAL_LEXICAL_TRACE_IDS: [&str; 1] =
    ["corpus.tei.metadata.v1.lexical_trace"];

pub const HALA_TEXT_ALL_LEXICAL_TRACE_SAMPLES: [HalaTextLexicalTraceSampleEntry; 5] = [
    CORPUS_RESEARCH_REVIEW_V1_LEXICAL_TRACE,
    CORPUS_ENTERPRISE_KB_V1_LEXICAL_TRACE,
    CORPUS_PAPER_SECTIONS_V1_LEXICAL_TRACE,
    CORPUS_JATS_METADATA_V1_LEXICAL_TRACE,
    CORPUS_TEI_METADATA_V1_LEXICAL_TRACE,
];

pub fn hala_text_foundation_packet() -> HalaTextFoundationPacket {
    HalaTextFoundationPacket {
        packet: HALA_TEXT_FOUNDATION_PACKET,
        stage: HalaTextStage::FoundationFrozen,
        frozen_objects: &HALA_TEXT_FROZEN_OBJECTS,
        public_capabilities: &HALA_TEXT_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_TEXT_INTERNAL_VALIDATION_CAPABILITIES,
        packet_acceptance_case_ids: &HALA_TEXT_PACKET_ACCEPTANCE_CASE_IDS,
        supplemental_acceptance_case_ids: &HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_CASE_IDS,
        packet_acceptance_gate_ids: &HALA_TEXT_PACKET_ACCEPTANCE_GATE_IDS,
        supplemental_acceptance_gate_ids: &HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_GATE_IDS,
        packet_lexical_trace_ids: &HALA_TEXT_PACKET_LEXICAL_TRACE_IDS,
        supplemental_lexical_trace_ids: &HALA_TEXT_SUPPLEMENTAL_LEXICAL_TRACE_IDS,
        hardware_evaluation_lanes: &HALA_TEXT_HARDWARE_EVALUATION_LANES,
        workflow_services: &HALA_TEXT_WORKFLOW_SERVICES,
        shared_foundation_entries: &HALA_TEXT_SHARED_FOUNDATION_ENTRIES,
        acceptance_threshold_entries: &HALA_TEXT_ACCEPTANCE_THRESHOLD_ENTRIES,
        external_bridge_policy_entries: &HALA_TEXT_BRIDGE_POLICY_ENTRIES,
        formal_objects: &HALA_TEXT_FORMAL_OBJECTS,
        object_semantic_contracts: &HALA_TEXT_OBJECT_SEMANTIC_CONTRACTS,
        workflows: &HALA_TEXT_WORKFLOWS,
        acceptance_gates: &HALA_TEXT_ACCEPTANCE_GATES,
        template_assets: &HALA_TEXT_TEMPLATE_ASSETS,
        runtime_bindings: &HALA_TEXT_RUNTIME_BINDINGS,
        capability_commitments: &HALA_TEXT_CAPABILITY_COMMITMENTS,
        promotion_milestones: &HALA_TEXT_PROMOTION_MILESTONES,
        external_bridge_plans: &HALA_TEXT_EXTERNAL_BRIDGE_PLANS,
        formal_asset_return_paths: &HALA_TEXT_FORMAL_ASSET_RETURN_PATHS,
        dependency_alignments: &HALA_TEXT_DEPENDENCY_ALIGNMENTS,
        documentation_assets: &HALA_TEXT_DOCUMENTATION_ASSETS,
        stage_checklist: &HALA_TEXT_STAGE_CHECKLIST,
        lexical_trace_samples: &HALA_TEXT_PACKET_LEXICAL_TRACE_SAMPLES,
        all_lexical_trace_samples: &HALA_TEXT_ALL_LEXICAL_TRACE_SAMPLES,
        runtime_alignment: &HALA_TEXT_RUNTIME_ALIGNMENT,
        integration_targets: &HALA_TEXT_INTEGRATION_TARGETS,
        reference_profiles: &HALA_TEXT_REFERENCE_PROFILES,
        asset_paths: &HALA_TEXT_ASSET_PATHS,
    }
}

fn hala_text_workspace_diagnostic(
    code: &str,
    severity: HalaTextDiagnosticSeverity,
    message: &str,
    context: &[(&str, String)],
) -> HalaTextRuntimeDiagnosticRecord {
    HalaTextRuntimeDiagnosticRecord {
        code: code.to_string(),
        severity,
        message: message.to_string(),
        context: context
            .iter()
            .map(|(key, value)| HalaTextRuntimeDiagnosticContextEntry {
                key: (*key).to_string(),
                value: value.clone(),
            })
            .collect(),
    }
}

fn hala_text_bridge_matches_catalog_entry(
    bridge_plan: &HalaTextExternalBridgePlan,
    catalog_entry: &HalaTextCorpusCatalogEntry,
) -> bool {
    match bridge_plan.source_family {
        "xml" => matches!(catalog_entry.format_kind.as_str(), "xml" | "jats" | "tei"),
        source_family => catalog_entry.format_kind == source_family,
    }
}

fn hala_text_acceptance_case_by_id(case_id: &str) -> Option<&'static HalaTextAcceptanceCase> {
    HALA_TEXT_ACCEPTANCE_CASES
        .iter()
        .find(|item| item.case_id == case_id)
}

pub fn hala_text_acceptance_cases() -> &'static [HalaTextAcceptanceCase] {
    &HALA_TEXT_ACCEPTANCE_CASES
}

fn hala_text_acceptance_asset_bytes(asset_path: &str) -> Option<&'static [u8]> {
    match asset_path {
        "rsrc/hala-text/corpora/research_review_utf8.txt" => {
            Some(HALA_TEXT_RESEARCH_REVIEW_UTF8_BYTES)
        }
        "rsrc/hala-text/corpora/research_review_latin1.txt" => {
            Some(HALA_TEXT_RESEARCH_REVIEW_LATIN1_BYTES)
        }
        "rsrc/hala-text/corpora/enterprise_kb.csv" => Some(HALA_TEXT_ENTERPRISE_KB_UTF8_BYTES),
        "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv" => {
            Some(HALA_TEXT_ENTERPRISE_KB_CP1252_BYTES)
        }
        "rsrc/hala-text/corpora/paper_sections.jsonl" => Some(HALA_TEXT_PAPER_SECTIONS_UTF8_BYTES),
        "rsrc/hala-text/corpora/paper_sections_utf16.jsonl" => {
            Some(HALA_TEXT_PAPER_SECTIONS_UTF16_BYTES)
        }
        "rsrc/hala-text/corpora/jats_metadata.xml" => Some(HALA_TEXT_JATS_METADATA_BYTES),
        "rsrc/hala-text/corpora/tei_metadata.tei.xml" => Some(HALA_TEXT_TEI_METADATA_BYTES),
        _ => None,
    }
}

fn hala_text_detect_acceptance_encoding(bytes: &[u8]) -> &'static str {
    if bytes.starts_with(&[0xEF, 0xBB, 0xBF]) {
        return "utf-8-sig";
    }
    if bytes.starts_with(&[0xFF, 0xFE]) {
        return "utf-16-le";
    }
    if bytes.starts_with(&[0xFE, 0xFF]) {
        return "utf-16-be";
    }

    let even_zeroes = bytes
        .iter()
        .enumerate()
        .filter(|(index, byte)| index % 2 == 0 && **byte == 0)
        .count();
    let odd_zeroes = bytes
        .iter()
        .enumerate()
        .filter(|(index, byte)| index % 2 == 1 && **byte == 0)
        .count();
    let pairs = bytes.len() / 2;
    if pairs >= 8 {
        if odd_zeroes > pairs / 3 && even_zeroes < pairs / 12 {
            return "utf-16-le";
        }
        if even_zeroes > pairs / 3 && odd_zeroes < pairs / 12 {
            return "utf-16-be";
        }
    }

    if std::str::from_utf8(bytes).is_ok() {
        return "utf-8";
    }
    if bytes.iter().any(|byte| {
        matches!(
            *byte,
            0x80 | 0x82
                | 0x83
                | 0x84
                | 0x85
                | 0x86
                | 0x87
                | 0x88
                | 0x89
                | 0x8A
                | 0x8B
                | 0x8C
                | 0x8E
                | 0x91
                | 0x92
                | 0x93
                | 0x94
                | 0x95
                | 0x96
                | 0x97
                | 0x98
                | 0x99
                | 0x9A
                | 0x9B
                | 0x9C
                | 0x9E
                | 0x9F
        )
    }) {
        return "cp1252";
    }
    "latin-1"
}

fn hala_text_cp1252_char(byte: u8) -> Option<char> {
    match byte {
        0x80 => Some('\u{20AC}'),
        0x82 => Some('\u{201A}'),
        0x83 => Some('\u{0192}'),
        0x84 => Some('\u{201E}'),
        0x85 => Some('\u{2026}'),
        0x86 => Some('\u{2020}'),
        0x87 => Some('\u{2021}'),
        0x88 => Some('\u{02C6}'),
        0x89 => Some('\u{2030}'),
        0x8A => Some('\u{0160}'),
        0x8B => Some('\u{2039}'),
        0x8C => Some('\u{0152}'),
        0x8E => Some('\u{017D}'),
        0x91 => Some('\u{2018}'),
        0x92 => Some('\u{2019}'),
        0x93 => Some('\u{201C}'),
        0x94 => Some('\u{201D}'),
        0x95 => Some('\u{2022}'),
        0x96 => Some('\u{2013}'),
        0x97 => Some('\u{2014}'),
        0x98 => Some('\u{02DC}'),
        0x99 => Some('\u{2122}'),
        0x9A => Some('\u{0161}'),
        0x9B => Some('\u{203A}'),
        0x9C => Some('\u{0153}'),
        0x9E => Some('\u{017E}'),
        0x9F => Some('\u{0178}'),
        0x81 | 0x8D | 0x8F | 0x90 | 0x9D => None,
        _ => Some(byte as char),
    }
}

fn hala_text_decode_utf16(bytes: &[u8], little_endian: bool) -> (String, usize) {
    let mut units = Vec::with_capacity(bytes.len() / 2);
    let mut replacement_count = 0usize;
    let mut chunks = bytes.chunks_exact(2);

    for chunk in &mut chunks {
        let unit = if little_endian {
            u16::from_le_bytes([chunk[0], chunk[1]])
        } else {
            u16::from_be_bytes([chunk[0], chunk[1]])
        };
        units.push(unit);
    }
    if !chunks.remainder().is_empty() {
        replacement_count += 1;
    }

    let mut text = String::new();
    for decoded in std::char::decode_utf16(units.into_iter()) {
        match decoded {
            Ok('\u{FEFF}') if text.is_empty() => {}
            Ok(ch) => text.push(ch),
            Err(_) => {
                text.push(char::REPLACEMENT_CHARACTER);
                replacement_count += 1;
            }
        }
    }
    (text, replacement_count)
}

fn hala_text_decode_acceptance_bytes(bytes: &[u8], encoding: &str) -> (String, usize) {
    match encoding {
        "utf-8-sig" => {
            let payload = bytes.strip_prefix(&[0xEF, 0xBB, 0xBF]).unwrap_or(bytes);
            let text = String::from_utf8_lossy(payload).into_owned();
            let replacement_count = text
                .chars()
                .filter(|ch| *ch == char::REPLACEMENT_CHARACTER)
                .count();
            (text, replacement_count)
        }
        "utf-8" => {
            let text = String::from_utf8_lossy(bytes).into_owned();
            let replacement_count = text
                .chars()
                .filter(|ch| *ch == char::REPLACEMENT_CHARACTER)
                .count();
            (text, replacement_count)
        }
        "utf-16-le" => {
            let payload = bytes.strip_prefix(&[0xFF, 0xFE]).unwrap_or(bytes);
            hala_text_decode_utf16(payload, true)
        }
        "utf-16-be" => {
            let payload = bytes.strip_prefix(&[0xFE, 0xFF]).unwrap_or(bytes);
            hala_text_decode_utf16(payload, false)
        }
        "cp1252" => {
            let mut text = String::new();
            let mut replacement_count = 0usize;
            for byte in bytes {
                if let Some(ch) = hala_text_cp1252_char(*byte) {
                    text.push(ch);
                } else {
                    text.push(char::REPLACEMENT_CHARACTER);
                    replacement_count += 1;
                }
            }
            (text, replacement_count)
        }
        "latin-1" => (bytes.iter().map(|byte| *byte as char).collect(), 0),
        _ => {
            let text = String::from_utf8_lossy(bytes).into_owned();
            let replacement_count = text
                .chars()
                .filter(|ch| *ch == char::REPLACEMENT_CHARACTER)
                .count();
            (text, replacement_count)
        }
    }
}

fn hala_text_encoding_compatible(expected: &str, observed: &str) -> bool {
    expected == observed
        || (expected == "utf-8" && (observed == "ascii" || observed == "utf-8-sig"))
        || (expected == "latin-1" && observed == "cp1252")
}

fn hala_text_acceptance_record_count(format_kind: &str, text: &str) -> usize {
    match format_kind {
        "csv" => text
            .lines()
            .filter(|line| !line.trim().is_empty())
            .count()
            .saturating_sub(1),
        "jsonl" => text.lines().filter(|line| !line.trim().is_empty()).count(),
        _ => {
            if text.trim().is_empty() {
                0
            } else {
                1
            }
        }
    }
}

fn hala_text_control_code_residue(text: &str) -> usize {
    text.chars()
        .filter(|ch| ch.is_control() && *ch != '\n' && *ch != '\r' && *ch != '\t')
        .count()
}

fn hala_text_metadata_overhead_ratio(case_id: &str, normalized_bytes: usize) -> f64 {
    if normalized_bytes == 0 {
        return 0.0;
    }
    let metadata_bytes = hala_text_corpus_catalog()
        .iter()
        .find(|entry| {
            entry.acceptance_case_id == case_id
                || entry
                    .acceptance_case_ids
                    .iter()
                    .any(|acceptance_case_id| acceptance_case_id == case_id)
        })
        .map(|entry| entry.metadata_fields.join(",").len())
        .unwrap_or_default();
    metadata_bytes as f64 / normalized_bytes as f64
}

fn hala_text_metric_passes(comparator: &str, actual: f64, threshold: f64) -> bool {
    match comparator {
        ">=" => actual + f64::EPSILON >= threshold,
        "<=" => actual <= threshold + f64::EPSILON,
        ">" => actual > threshold,
        "<" => actual < threshold,
        "==" => (actual - threshold).abs() <= f64::EPSILON,
        _ => false,
    }
}

pub fn hala_text_run_acceptance_case(
    acceptance_case: &HalaTextAcceptanceCase,
) -> HalaTextAcceptanceCaseReport {
    let mut diagnostics = Vec::new();
    let Some(bytes) = hala_text_acceptance_asset_bytes(acceptance_case.asset_path) else {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_ACCEPTANCE_ASSET_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "frozen acceptance case asset is not embedded in the text resource crate",
            &[("case_id", acceptance_case.case_id.to_string())],
        ));
        return HalaTextAcceptanceCaseReport {
            case_id: acceptance_case.case_id.to_string(),
            asset_path: acceptance_case.asset_path.to_string(),
            format_kind: acceptance_case.format_kind.to_string(),
            expected_encoding: acceptance_case.expected_encoding.to_string(),
            observed_encoding: "unknown".to_string(),
            expected_record_count: acceptance_case.expected_record_count,
            observed_record_count: 0,
            character_count: 0,
            replacement_character_count: 0,
            control_code_residue: 0,
            normalized_bytes: 0,
            bytes_per_character: 0.0,
            metadata_overhead_ratio: 0.0,
            passed: false,
            diagnostics,
        };
    };

    let observed_encoding = hala_text_detect_acceptance_encoding(bytes);
    let (text, replacement_character_count) =
        hala_text_decode_acceptance_bytes(bytes, observed_encoding);
    let observed_record_count =
        hala_text_acceptance_record_count(acceptance_case.format_kind, &text);
    let character_count = text.chars().count();
    let normalized_bytes = text.as_bytes().len();
    let bytes_per_character = if character_count == 0 {
        0.0
    } else {
        normalized_bytes as f64 / character_count as f64
    };
    let metadata_overhead_ratio =
        hala_text_metadata_overhead_ratio(acceptance_case.case_id, normalized_bytes);
    let control_code_residue = hala_text_control_code_residue(&text);
    let min_record_count_passed = acceptance_case.min_record_count == 0
        || observed_record_count >= acceptance_case.min_record_count;
    let min_character_count_passed = acceptance_case.min_character_count == 0
        || character_count >= acceptance_case.min_character_count;
    let passed =
        hala_text_encoding_compatible(acceptance_case.expected_encoding, observed_encoding)
            && observed_record_count == acceptance_case.expected_record_count
            && min_record_count_passed
            && min_character_count_passed
            && replacement_character_count == 0
            && control_code_residue == 0;

    diagnostics.push(hala_text_workspace_diagnostic(
        if passed {
            "HALA_TEXT_ACCEPTANCE_CASE_READY"
        } else {
            "HALA_TEXT_ACCEPTANCE_CASE_FAILED"
        },
        if passed {
            HalaTextDiagnosticSeverity::Info
        } else {
            HalaTextDiagnosticSeverity::Error
        },
        if passed {
            "frozen acceptance case matched its encoding, record-count, and clean-text contract"
        } else {
            "frozen acceptance case drifted from its encoding, record-count, or clean-text contract"
        },
        &[
            ("case_id", acceptance_case.case_id.to_string()),
            (
                "expected_encoding",
                acceptance_case.expected_encoding.to_string(),
            ),
            ("observed_encoding", observed_encoding.to_string()),
            ("observed_record_count", observed_record_count.to_string()),
        ],
    ));

    HalaTextAcceptanceCaseReport {
        case_id: acceptance_case.case_id.to_string(),
        asset_path: acceptance_case.asset_path.to_string(),
        format_kind: acceptance_case.format_kind.to_string(),
        expected_encoding: acceptance_case.expected_encoding.to_string(),
        observed_encoding: observed_encoding.to_string(),
        expected_record_count: acceptance_case.expected_record_count,
        observed_record_count,
        character_count,
        replacement_character_count,
        control_code_residue,
        normalized_bytes,
        bytes_per_character,
        metadata_overhead_ratio,
        passed,
        diagnostics,
    }
}

fn hala_text_field_completion_ratio(total: usize, complete: usize) -> f64 {
    if total == 0 {
        0.0
    } else {
        complete as f64 / total as f64
    }
}

fn hala_text_term_alias_field_completion() -> f64 {
    let records = hala_text_term_alias_glossary();
    let complete = records
        .iter()
        .filter(|record| {
            !record.term_id.is_empty()
                && !record.canonical_name.is_empty()
                && !record.primary_alias.is_empty()
                && !record.aliases_json.is_empty()
                && record.alias_count > 0
                && !record.owner_workflows.is_empty()
                && !record.lineage_tags.is_empty()
                && !record.diagnostic_labels.is_empty()
                && record.version_trace_count == record.version_trace.len()
                && record.diagnostic_trace_count == record.diagnostics.len()
        })
        .count();
    hala_text_field_completion_ratio(records.len(), complete)
}

fn hala_text_relation_sample_field_completion() -> f64 {
    let samples = hala_text_entity_relation_sample_set();
    let term_ids: HashSet<&str> = hala_text_term_alias_glossary()
        .iter()
        .map(|record| record.term_id.as_str())
        .collect();
    let corpus_ids: HashSet<&str> = hala_text_corpus_catalog()
        .iter()
        .map(|entry| entry.corpus_id.as_str())
        .collect();
    let complete = samples
        .iter()
        .filter(|sample| {
            !sample.sample_id.is_empty()
                && corpus_ids.contains(sample.source_corpus_id.as_str())
                && term_ids.contains(sample.head_term_id.as_str())
                && term_ids.contains(sample.tail_term_id.as_str())
                && !sample.entities_json.is_empty()
                && !sample.relations_json.is_empty()
                && sample.entity_count == sample.entity_ids.len()
                && sample.relation_count == sample.relation_ids.len()
                && !sample.consumer_workflows.is_empty()
                && sample.version_trace_count == sample.version_trace.len()
                && sample.diagnostic_trace_count == sample.diagnostics.len()
        })
        .count();
    hala_text_field_completion_ratio(samples.len(), complete)
}

fn hala_text_task_sheet_field_completion() -> f64 {
    let tasks = hala_text_literature_parsing_task_sheet();
    let corpus_ids: HashSet<&str> = hala_text_corpus_catalog()
        .iter()
        .map(|entry| entry.corpus_id.as_str())
        .collect();
    let complete = tasks
        .iter()
        .filter(|task| {
            !task.task_id.is_empty()
                && !task.workflow_id.is_empty()
                && !task.input_object.is_empty()
                && !task.output_object.is_empty()
                && !task.input_corpus_ids.is_empty()
                && task
                    .input_corpus_ids
                    .iter()
                    .all(|corpus_id| corpus_ids.contains(corpus_id.as_str()))
                && task.scheduler_lane == "task_scheduler"
                && !task.downstream_workflows.is_empty()
                && !task.template_ids.is_empty()
                && task.version_trace_count == task.version_trace.len()
                && task.diagnostic_trace_count == task.diagnostics.len()
        })
        .count();
    hala_text_field_completion_ratio(tasks.len(), complete)
}

fn hala_text_lexical_trace_field_completion() -> f64 {
    let traces = &HALA_TEXT_PACKET_LEXICAL_TRACE_SAMPLES;
    let complete = traces
        .iter()
        .filter(|trace| {
            !trace.trace_id.is_empty()
                && !trace.document_id.is_empty()
                && !trace.asset_path.is_empty()
                && !trace.rules_seen.is_empty()
                && !trace.tokens.is_empty()
                && trace.token_count >= trace.tokens.len()
                && !trace.version_trace.is_empty()
                && !trace.diagnostics.is_empty()
        })
        .count();
    hala_text_field_completion_ratio(traces.len(), complete)
}

fn hala_text_acceptance_metric_value(
    metric_id: &str,
    case_reports: &[HalaTextAcceptanceCaseReport],
) -> Option<f64> {
    match metric_id {
        "public_case_pass_ratio" => Some(hala_text_field_completion_ratio(
            case_reports.len(),
            case_reports.iter().filter(|report| report.passed).count(),
        )),
        "public_encoding_variant_count" => {
            let mut encodings = HashSet::new();
            for report in case_reports.iter().filter(|report| report.passed) {
                encodings.insert(report.observed_encoding.as_str());
            }
            Some(encodings.len() as f64)
        }
        "min_decoded_character_ratio" => Some(
            case_reports
                .iter()
                .map(|report| {
                    if report.character_count == 0 {
                        0.0
                    } else {
                        (report.character_count - report.replacement_character_count) as f64
                            / report.character_count as f64
                    }
                })
                .fold(1.0, f64::min),
        ),
        "max_control_code_residue" => case_reports
            .iter()
            .map(|report| report.control_code_residue as f64)
            .reduce(f64::max),
        "term_alias_field_completion" => Some(hala_text_term_alias_field_completion()),
        "relation_sample_field_completion" => Some(hala_text_relation_sample_field_completion()),
        "task_sheet_field_completion" => Some(hala_text_task_sheet_field_completion()),
        "lexical_trace_field_completion" => Some(hala_text_lexical_trace_field_completion()),
        "max_normalized_bytes_per_character" => case_reports
            .iter()
            .map(|report| report.bytes_per_character)
            .reduce(f64::max),
        "max_metadata_overhead_ratio" => case_reports
            .iter()
            .map(|report| report.metadata_overhead_ratio)
            .reduce(f64::max),
        _ => None,
    }
}

pub fn hala_text_evaluate_acceptance(public_only: bool) -> HalaTextAcceptanceSuiteEvaluation {
    let selected_case_ids: Vec<&str> = if public_only {
        HALA_TEXT_PACKET_ACCEPTANCE_CASE_IDS.to_vec()
    } else {
        HALA_TEXT_PACKET_ACCEPTANCE_CASE_IDS
            .iter()
            .chain(HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_CASE_IDS.iter())
            .copied()
            .collect()
    };
    let case_reports: Vec<HalaTextAcceptanceCaseReport> = selected_case_ids
        .iter()
        .filter_map(|case_id| hala_text_acceptance_case_by_id(case_id))
        .map(hala_text_run_acceptance_case)
        .collect();
    let gate_ids: Vec<&str> = HALA_TEXT_PACKET_ACCEPTANCE_GATE_IDS
        .iter()
        .chain(HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_GATE_IDS.iter())
        .copied()
        .collect();
    let mut gate_reports = Vec::new();
    let mut failing_gate_ids = Vec::new();
    let mut diagnostics = Vec::new();

    for gate_id in gate_ids {
        let Some(gate) = HALA_TEXT_ACCEPTANCE_GATES
            .iter()
            .find(|item| item.gate_id == gate_id)
        else {
            failing_gate_ids.push(gate_id.to_string());
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_ACCEPTANCE_GATE_MISSING",
                HalaTextDiagnosticSeverity::Error,
                "frozen acceptance gate id is not materialized in the Rust text packet",
                &[("gate_id", gate_id.to_string())],
            ));
            continue;
        };
        let actual =
            hala_text_acceptance_metric_value(gate.metric_id, &case_reports).unwrap_or(0.0);
        let passed = hala_text_metric_passes(gate.comparator, actual, gate.threshold);
        if !passed {
            failing_gate_ids.push(gate.gate_id.to_string());
        }
        gate_reports.push(HalaTextAcceptanceGateReport {
            gate_id: gate.gate_id.to_string(),
            metric_id: gate.metric_id.to_string(),
            comparator: gate.comparator.to_string(),
            threshold: gate.threshold,
            actual,
            unit: gate.unit.to_string(),
            passed,
            diagnostics: vec![hala_text_workspace_diagnostic(
                if passed {
                    "HALA_TEXT_ACCEPTANCE_GATE_READY"
                } else {
                    "HALA_TEXT_ACCEPTANCE_GATE_FAILED"
                },
                if passed {
                    HalaTextDiagnosticSeverity::Info
                } else {
                    HalaTextDiagnosticSeverity::Error
                },
                if passed {
                    "frozen acceptance gate satisfied its threshold"
                } else {
                    "frozen acceptance gate failed its threshold"
                },
                &[
                    ("gate_id", gate.gate_id.to_string()),
                    ("metric_id", gate.metric_id.to_string()),
                    ("actual", format!("{actual:.6}")),
                    ("threshold", format!("{:.6}", gate.threshold)),
                ],
            )],
        });
    }

    let passed = case_reports.iter().all(|report| report.passed)
        && gate_reports.iter().all(|report| report.passed)
        && failing_gate_ids.is_empty();
    diagnostics.push(hala_text_workspace_diagnostic(
        if passed {
            "HALA_TEXT_ACCEPTANCE_SUITE_READY"
        } else {
            "HALA_TEXT_ACCEPTANCE_SUITE_FAILED"
        },
        if passed {
            HalaTextDiagnosticSeverity::Info
        } else {
            HalaTextDiagnosticSeverity::Error
        },
        if passed {
            "text foundation acceptance case and gate reports are frozen and passing"
        } else {
            "text foundation acceptance reports include failing cases or gates"
        },
        &[
            ("public_only", public_only.to_string()),
            ("case_report_count", case_reports.len().to_string()),
            ("gate_report_count", gate_reports.len().to_string()),
            ("failing_gate_ids", failing_gate_ids.join(",")),
        ],
    ));

    HalaTextAcceptanceSuiteEvaluation {
        public_only,
        case_reports,
        gate_reports,
        failing_gate_ids,
        diagnostics,
        passed,
    }
}

fn hala_text_workspace_audit_formal_assets(
    packet: &HalaTextFoundationPacket,
    corpus_catalog: &[HalaTextCorpusCatalogEntry],
    literature_tasks: &[HalaTextLiteratureParsingTask],
    term_glossary: &[HalaTextTermAliasRecord],
    relation_samples: &[HalaTextEntityRelationSample],
    diagnostics: &mut Vec<HalaTextRuntimeDiagnosticRecord>,
) {
    let formal_object_ids: HashSet<&str> = packet
        .formal_objects
        .iter()
        .map(|item| item.object_id)
        .collect();
    let integration_target_ids: HashSet<&str> =
        packet.integration_targets.iter().copied().collect();
    let workflow_ids: HashSet<&str> = packet
        .workflows
        .iter()
        .map(|item| item.workflow_id)
        .collect();
    let template_ids: HashSet<&str> = packet
        .template_assets
        .iter()
        .map(|item| item.template_id)
        .collect();
    let template_assets_by_id: HashMap<&str, &HalaTextTemplateAsset> = packet
        .template_assets
        .iter()
        .map(|item| (item.template_id, item))
        .collect();
    let acceptance_case_ids: HashSet<&str> = hala_text_acceptance_cases()
        .iter()
        .map(|item| item.case_id)
        .collect();
    let bridge_plans_by_id: HashMap<&str, &HalaTextExternalBridgePlan> = packet
        .external_bridge_plans
        .iter()
        .map(|item| (item.bridge_id, item))
        .collect();
    let catalog_by_id: HashMap<&str, &HalaTextCorpusCatalogEntry> = corpus_catalog
        .iter()
        .map(|item| (item.corpus_id.as_str(), item))
        .collect();
    let corpus_ids: HashSet<&str> = corpus_catalog
        .iter()
        .map(|item| item.corpus_id.as_str())
        .collect();
    let term_ids: HashSet<&str> = term_glossary
        .iter()
        .map(|item| item.term_id.as_str())
        .collect();
    let corpus_record_kind = "text_corpus_catalog_entry";
    let task_record_kind = "literature_parsing_task_sheet";
    let term_record_kind = "term_alias_glossary";
    let relation_record_kind = "entity_relation_sample_set";
    let expected_return_targets = [
        "text_intake_report",
        "text_corpus_catalog",
        "literature_parsing_task_sheet",
        "term_alias_glossary",
        "entity_relation_sample_set",
    ];
    let observed_return_targets: Vec<&str> = packet
        .formal_asset_return_paths
        .iter()
        .map(|item| item.return_target)
        .collect();

    if corpus_catalog.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_CORPUS_CATALOG_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "workspace entry did not materialize the frozen text corpus catalog asset",
            &[("asset_id", "text_corpus_catalog".to_string())],
        ));
    }
    if literature_tasks.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_TASK_SHEET_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "workspace entry did not materialize the frozen literature task sheet asset",
            &[("asset_id", "literature_parsing_task_sheet".to_string())],
        ));
    }
    if term_glossary.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_TERM_GLOSSARY_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "workspace entry did not materialize the frozen term alias glossary asset",
            &[("asset_id", "term_alias_glossary".to_string())],
        ));
    }
    if relation_samples.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_RELATION_SAMPLE_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "workspace entry did not materialize the frozen entity relation sample asset",
            &[("asset_id", "entity_relation_sample_set".to_string())],
        ));
    }

    if observed_return_targets.as_slice() != expected_return_targets {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_RETURN_PATH_DRIFT",
            HalaTextDiagnosticSeverity::Warning,
            "formal asset return path inventory drifted from the frozen workspace contract",
            &[("observed_return_targets", observed_return_targets.join(","))],
        ));
    }

    for return_path in packet.formal_asset_return_paths {
        if !formal_object_ids.contains(return_path.asset_id) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RETURN_ASSET_UNKNOWN",
                HalaTextDiagnosticSeverity::Warning,
                "formal asset return path references an unknown formal object identifier",
                &[("asset_id", return_path.asset_id.to_string())],
            ));
        }
        if !formal_object_ids.contains(return_path.return_target) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RETURN_TARGET_UNKNOWN",
                HalaTextDiagnosticSeverity::Warning,
                "formal asset return path references an unknown return target identifier",
                &[("return_target", return_path.return_target.to_string())],
            ));
        }
    }

    for entry in corpus_catalog {
        if entry.corpus_id.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_ID_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry is missing its frozen corpus identifier",
                &[("asset_path", entry.asset_path.clone())],
            ));
        }
        if entry.workspace_object_kind != corpus_record_kind {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_OBJECT_KIND_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry is missing the formal workspace object kind marker",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    (
                        "workspace_object_kind",
                        entry.workspace_object_kind.clone(),
                    ),
                ],
            ));
        }
        if !packet.asset_paths.contains(&entry.asset_path.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_ASSET_NOT_INDEXED",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry asset path is not listed in the frozen packet asset inventory",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    ("asset_path", entry.asset_path.clone()),
                ],
            ));
        }
        if !workflow_ids.contains(entry.workflow_id.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_WORKFLOW_UNKNOWN",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry references an unknown workflow contract",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    ("workflow_id", entry.workflow_id.clone()),
                ],
            ));
        }
        if !entry.acceptance_case_id.is_empty()
            && !acceptance_case_ids.contains(entry.acceptance_case_id.as_str())
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_PRIMARY_CASE_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry primary acceptance case is missing from the frozen acceptance inventory",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    ("case_id", entry.acceptance_case_id.clone()),
                ],
            ));
        }
        for case_id in &entry.acceptance_case_ids {
            if !acceptance_case_ids.contains(case_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_CORPUS_CASE_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "corpus catalog entry references a missing acceptance case",
                    &[
                        ("corpus_id", entry.corpus_id.clone()),
                        ("case_id", case_id.clone()),
                    ],
                ));
            }
        }
        if !entry.acceptance_case_id.is_empty()
            && !entry
                .acceptance_case_ids
                .iter()
                .any(|case_id| case_id == &entry.acceptance_case_id)
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_CASESET_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry primary acceptance case is not included in its declared acceptance case set",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    ("case_id", entry.acceptance_case_id.clone()),
                ],
            ));
        }
        if entry.workflow_lanes.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_WORKFLOW_LANES_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry is missing workflow lane routing metadata",
                &[("corpus_id", entry.corpus_id.clone())],
            ));
        }
        for workflow_id in &entry.workflow_lanes {
            if !workflow_ids.contains(workflow_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_CORPUS_WORKFLOW_LANE_UNKNOWN",
                    HalaTextDiagnosticSeverity::Warning,
                    "corpus catalog entry references an unknown workflow lane",
                    &[
                        ("corpus_id", entry.corpus_id.clone()),
                        ("workflow_id", workflow_id.clone()),
                    ],
                ));
            }
        }
        if !entry.workflow_id.is_empty()
            && !entry
                .workflow_lanes
                .iter()
                .any(|workflow_id| workflow_id == &entry.workflow_id)
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_PRIMARY_WORKFLOW_LANE_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry primary workflow is not included in its declared workflow lanes",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    ("workflow_id", entry.workflow_id.clone()),
                ],
            ));
        }
        if entry.metadata_fields.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_METADATA_FIELDS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry is missing metadata fields required for workspace replay",
                &[("corpus_id", entry.corpus_id.clone())],
            ));
        }
        if entry.integration_targets.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_INTEGRATION_TARGETS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry is missing integration targets required for unified workspace routing",
                &[("corpus_id", entry.corpus_id.clone())],
            ));
        }
        for target in &entry.integration_targets {
            if !integration_target_ids.contains(target.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_CORPUS_INTEGRATION_TARGET_UNKNOWN",
                    HalaTextDiagnosticSeverity::Warning,
                    "corpus catalog entry references an unknown integration target",
                    &[
                        ("corpus_id", entry.corpus_id.clone()),
                        ("integration_target", target.clone()),
                    ],
                ));
            }
        }
        if entry.workspace_views.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_WORKSPACE_VIEWS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry is missing workspace views required for compare and archive surfaces",
                &[("corpus_id", entry.corpus_id.clone())],
            ));
        }
        for reuse_target in &entry.reuse_targets {
            if !formal_object_ids.contains(reuse_target.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_CORPUS_REUSE_TARGET_UNKNOWN",
                    HalaTextDiagnosticSeverity::Warning,
                    "corpus catalog entry references an unknown formal reuse target",
                    &[
                        ("corpus_id", entry.corpus_id.clone()),
                        ("reuse_target", reuse_target.clone()),
                    ],
                ));
            }
        }
        if entry.version_trace_count != entry.version_trace.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_VERSION_TRACE_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry version trace count does not match the version trace table",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    (
                        "version_trace_count",
                        entry.version_trace_count.to_string(),
                    ),
                    ("actual", entry.version_trace.len().to_string()),
                ],
            ));
        }
        if entry.diagnostic_trace_count != entry.diagnostics.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_CORPUS_DIAGNOSTIC_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "corpus catalog entry diagnostic trace count does not match the diagnostic table",
                &[
                    ("corpus_id", entry.corpus_id.clone()),
                    (
                        "diagnostic_trace_count",
                        entry.diagnostic_trace_count.to_string(),
                    ),
                    ("actual", entry.diagnostics.len().to_string()),
                ],
            ));
        }
    }

    for task in literature_tasks {
        if task.workspace_object_kind != task_record_kind {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_KIND_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet entry is missing the formal workspace object kind marker",
                &[
                    ("task_id", task.task_id.clone()),
                    (
                        "workspace_object_kind",
                        task.workspace_object_kind.clone(),
                    ),
                ],
            ));
        }
        if !workflow_ids.contains(task.workflow_id.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_WORKFLOW_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet references an unknown workflow contract",
                &[
                    ("task_id", task.task_id.clone()),
                    ("workflow_id", task.workflow_id.clone()),
                ],
            ));
        }
        if !formal_object_ids.contains(task.input_object.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_INPUT_UNKNOWN",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet input object is not frozen as a formal object",
                &[
                    ("task_id", task.task_id.clone()),
                    ("input_object", task.input_object.clone()),
                ],
            ));
        }
        if !formal_object_ids.contains(task.output_object.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_PRIMARY_OUTPUT_UNKNOWN",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet primary output is not frozen as a formal object",
                &[
                    ("task_id", task.task_id.clone()),
                    ("output_object", task.output_object.clone()),
                ],
            ));
        }
        if !task.acceptance_case_id.is_empty()
            && !acceptance_case_ids.contains(task.acceptance_case_id.as_str())
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_PRIMARY_CASE_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet primary acceptance case is missing from the frozen acceptance inventory",
                &[
                    ("task_id", task.task_id.clone()),
                    ("case_id", task.acceptance_case_id.clone()),
                ],
            ));
        }
        if !packet.asset_paths.contains(&task.asset_path.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_ASSET_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet references a backing asset outside the frozen packet inventory",
                &[
                    ("task_id", task.task_id.clone()),
                    ("asset_path", task.asset_path.clone()),
                ],
            ));
        }
        for corpus_id in &task.input_corpus_ids {
            if !corpus_ids.contains(corpus_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_CORPUS_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet references an unknown corpus catalog identifier",
                    &[
                        ("task_id", task.task_id.clone()),
                        ("corpus_id", corpus_id.clone()),
                    ],
                ));
            }
        }
        for case_id in &task.acceptance_case_ids {
            if !acceptance_case_ids.contains(case_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_CASE_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet references a missing acceptance case",
                    &[("task_id", task.task_id.clone()), ("case_id", case_id.clone())],
                ));
            }
        }
        if task.scheduler_lane != "task_scheduler" {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_SCHEDULER_LANE_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet should stay on the unified task scheduler lane during foundation freeze",
                &[
                    ("task_id", task.task_id.clone()),
                    ("scheduler_lane", task.scheduler_lane.clone()),
                ],
            ));
        }
        if task.downstream_workflows.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_DOWNSTREAM_WORKFLOWS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet is missing downstream workflow routing metadata",
                &[("task_id", task.task_id.clone())],
            ));
        }
        for workflow_id in &task.downstream_workflows {
            if !workflow_ids.contains(workflow_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_DOWNSTREAM_WORKFLOW_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet references an unknown downstream workflow",
                    &[
                        ("task_id", task.task_id.clone()),
                        ("workflow_id", workflow_id.clone()),
                    ],
                ));
            }
        }
        if task.template_ids.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_TEMPLATES_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet is missing template asset references required for reproducible workflow handoff",
                &[("task_id", task.task_id.clone())],
            ));
        }
        for template_id in &task.template_ids {
            if !template_ids.contains(template_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_TEMPLATE_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet references an unknown frozen template asset",
                    &[
                        ("task_id", task.task_id.clone()),
                        ("template_id", template_id.clone()),
                    ],
                ));
                continue;
            }
            if let Some(template) = template_assets_by_id.get(template_id.as_str()) {
                if template.scenario != task.scenario.as_str() {
                    diagnostics.push(hala_text_workspace_diagnostic(
                        "HALA_TEXT_WORKSPACE_TASK_TEMPLATE_SCENARIO_MISMATCH",
                        HalaTextDiagnosticSeverity::Warning,
                        "literature task sheet template scenario does not match the task scenario",
                        &[
                            ("task_id", task.task_id.clone()),
                            ("template_id", template_id.clone()),
                            ("task_scenario", task.scenario.clone()),
                            ("template_scenario", template.scenario.to_string()),
                        ],
                    ));
                }
                if !task
                    .workflow_lanes
                    .iter()
                    .any(|workflow_id| workflow_id == template.workflow_id)
                {
                    diagnostics.push(hala_text_workspace_diagnostic(
                        "HALA_TEXT_WORKSPACE_TASK_TEMPLATE_WORKFLOW_MISMATCH",
                        HalaTextDiagnosticSeverity::Warning,
                        "literature task sheet template asset is not routed through one of the task workflow lanes",
                        &[
                            ("task_id", task.task_id.clone()),
                            ("template_id", template_id.clone()),
                            (
                                "template_workflow_id",
                                template.workflow_id.to_string(),
                            ),
                            ("workflow_lanes", task.workflow_lanes.join(",")),
                        ],
                    ));
                }
            }
        }

        let expected_bridge_ids: HashSet<&str> = task
            .input_corpus_ids
            .iter()
            .filter_map(|corpus_id| catalog_by_id.get(corpus_id.as_str()).copied())
            .flat_map(|catalog_entry| {
                packet
                    .external_bridge_plans
                    .iter()
                    .filter(move |bridge_plan| {
                        hala_text_bridge_matches_catalog_entry(bridge_plan, catalog_entry)
                    })
                    .map(|bridge_plan| bridge_plan.bridge_id)
            })
            .collect();
        let declared_bridge_ids: HashSet<&str> = task
            .required_bridge_ids
            .iter()
            .map(|item| item.as_str())
            .collect();
        let mut missing_bridge_ids: Vec<&str> = expected_bridge_ids
            .difference(&declared_bridge_ids)
            .copied()
            .collect();
        missing_bridge_ids.sort_unstable();
        if !missing_bridge_ids.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_BRIDGE_DECLARATION_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet consumes bridge-only corpus inputs without declaring the required bridge plan",
                &[
                    ("task_id", task.task_id.clone()),
                    ("missing_bridge_ids", missing_bridge_ids.join(",")),
                ],
            ));
        }

        for bridge_id in &task.required_bridge_ids {
            let Some(bridge_plan) = bridge_plans_by_id.get(bridge_id.as_str()) else {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_BRIDGE_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet references an unknown external bridge plan",
                    &[
                        ("task_id", task.task_id.clone()),
                        ("bridge_id", bridge_id.clone()),
                    ],
                ));
                continue;
            };

            if !bridge_plan
                .workflow_lanes
                .iter()
                .any(|workflow_id| *workflow_id == task.workflow_id.as_str())
            {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_BRIDGE_WORKFLOW_MISMATCH",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet bridge declaration is not routed through the task primary workflow",
                    &[
                        ("task_id", task.task_id.clone()),
                        ("bridge_id", bridge_id.clone()),
                        ("workflow_id", task.workflow_id.clone()),
                    ],
                ));
            }

            if !task
                .input_corpus_ids
                .iter()
                .filter_map(|corpus_id| catalog_by_id.get(corpus_id.as_str()).copied())
                .any(|catalog_entry| {
                    hala_text_bridge_matches_catalog_entry(bridge_plan, catalog_entry)
                })
            {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_BRIDGE_SOURCE_MISMATCH",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet bridge declaration does not match any declared input corpus family",
                    &[
                        ("task_id", task.task_id.clone()),
                        ("bridge_id", bridge_id.clone()),
                        ("source_family", bridge_plan.source_family.to_string()),
                    ],
                ));
            }
        }

        if !task.workflow_id.is_empty()
            && !task
                .workflow_lanes
                .iter()
                .any(|workflow_id| workflow_id == &task.workflow_id)
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_LANE_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet primary workflow is not included in its declared workflow lanes",
                &[
                    ("task_id", task.task_id.clone()),
                    ("workflow_id", task.workflow_id.clone()),
                ],
            ));
        }
        if !task.acceptance_case_id.is_empty()
            && !task
                .acceptance_case_ids
                .iter()
                .any(|case_id| case_id == &task.acceptance_case_id)
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_CASESET_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet primary acceptance case is not included in its declared acceptance case set",
                &[
                    ("task_id", task.task_id.clone()),
                    ("case_id", task.acceptance_case_id.clone()),
                ],
            ));
        }
        for output in &task.required_outputs {
            if !formal_object_ids.contains(output.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TASK_OUTPUT_UNKNOWN",
                    HalaTextDiagnosticSeverity::Warning,
                    "literature task sheet requires an output that is not frozen as a formal object",
                    &[("task_id", task.task_id.clone()), ("output", output.clone())],
                ));
            }
        }
        if task.version_trace_count != task.version_trace.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_VERSION_TRACE_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet version trace count does not match the version trace table",
                &[
                    ("task_id", task.task_id.clone()),
                    (
                        "version_trace_count",
                        task.version_trace_count.to_string(),
                    ),
                    ("actual", task.version_trace.len().to_string()),
                ],
            ));
        }
        if task.diagnostic_trace_count != task.diagnostics.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TASK_DIAGNOSTIC_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "literature task sheet diagnostic trace count does not match the diagnostic table",
                &[
                    ("task_id", task.task_id.clone()),
                    (
                        "diagnostic_trace_count",
                        task.diagnostic_trace_count.to_string(),
                    ),
                    ("actual", task.diagnostics.len().to_string()),
                ],
            ));
        }
    }

    for term in term_glossary {
        if term.workspace_object_kind != term_record_kind {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_METADATA_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record is missing the formal workspace object kind marker",
                &[("term_id", term.term_id.clone())],
            ));
        }
        if !packet.asset_paths.contains(&term.asset_path.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_ASSET_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "term alias glossary entry asset path is not listed in the frozen packet asset inventory",
                &[
                    ("term_id", term.term_id.clone()),
                    ("asset_path", term.asset_path.clone()),
                ],
            ));
        }
        if term.revision.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_REVISION_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record is missing revision metadata",
                &[("term_id", term.term_id.clone())],
            ));
        }
        let alias_names = hala_text_json_object_string_set(&term.aliases_json, "alias");
        if !term.primary_alias.is_empty() && !alias_names.contains(term.primary_alias.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_PRIMARY_ALIAS_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record primary alias is not materialized in the alias list",
                &[
                    ("term_id", term.term_id.clone()),
                    ("primary_alias", term.primary_alias.clone()),
                ],
            ));
        }
        if term.alias_count != hala_text_json_array_items(&term.aliases_json).len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_ALIAS_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record alias_count does not match the alias table",
                &[
                    ("term_id", term.term_id.clone()),
                    ("alias_count", term.alias_count.to_string()),
                    (
                        "actual",
                        hala_text_json_array_items(&term.aliases_json).len().to_string(),
                    ),
                ],
            ));
        }
        if term.version_trace_count != term.version_trace.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_VERSION_TRACE_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record version trace count does not match the version trace table",
                &[
                    ("term_id", term.term_id.clone()),
                    ("version_trace_count", term.version_trace_count.to_string()),
                    ("actual", term.version_trace.len().to_string()),
                ],
            ));
        }
        if term.diagnostic_trace_count != term.diagnostics.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_DIAGNOSTIC_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record diagnostic trace count does not match the diagnostic table",
                &[
                    ("term_id", term.term_id.clone()),
                    (
                        "diagnostic_trace_count",
                        term.diagnostic_trace_count.to_string(),
                    ),
                    ("actual", term.diagnostics.len().to_string()),
                ],
            ));
        }
        if term.owner_workflows.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_OWNER_WORKFLOWS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record is missing owner workflow metadata required for cross-module tracing",
                &[("term_id", term.term_id.clone())],
            ));
        }
        for workflow_id in &term.owner_workflows {
            if !workflow_ids.contains(workflow_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_TERM_OWNER_WORKFLOW_UNKNOWN",
                    HalaTextDiagnosticSeverity::Warning,
                    "term alias glossary entry references an unknown owner workflow",
                    &[
                        ("term_id", term.term_id.clone()),
                        ("workflow_id", workflow_id.clone()),
                    ],
                ));
            }
        }
        if term.lineage_tags.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_LINEAGE_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record is missing lineage tags required for module-to-module traceability",
                &[("term_id", term.term_id.clone())],
            ));
        }
        if term.diagnostic_labels.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_TERM_DIAGNOSTIC_LABELS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "term alias record is missing diagnostic labels required for audit replay",
                &[("term_id", term.term_id.clone())],
            ));
        }
    }

    for sample in relation_samples {
        if sample.workspace_object_kind != relation_record_kind {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_OBJECT_KIND_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample is missing the formal workspace object kind marker",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    (
                        "workspace_object_kind",
                        sample.workspace_object_kind.clone(),
                    ),
                ],
            ));
        }
        if !packet.asset_paths.contains(&sample.asset_path.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_ASSET_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample asset path is not listed in the frozen packet inventory",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    ("asset_path", sample.asset_path.clone()),
                ],
            ));
        }
        if !corpus_ids.contains(sample.source_corpus_id.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_CORPUS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample references an unknown source corpus identifier",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    ("source_corpus_id", sample.source_corpus_id.clone()),
                ],
            ));
        }
        if !sample.head_term_id.is_empty() && !term_ids.contains(sample.head_term_id.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_HEAD_TERM_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample references a missing head term",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    ("term_id", sample.head_term_id.clone()),
                ],
            ));
        }
        if !sample.tail_term_id.is_empty() && !term_ids.contains(sample.tail_term_id.as_str()) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_TAIL_TERM_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample references a missing tail term",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    ("term_id", sample.tail_term_id.clone()),
                ],
            ));
        }
        if sample.consumer_workflows.is_empty() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_CONSUMER_WORKFLOWS_MISSING",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample is missing consumer workflow routing metadata",
                &[("sample_id", sample.sample_id.clone())],
            ));
        }
        for workflow_id in &sample.consumer_workflows {
            if !workflow_ids.contains(workflow_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_RELATION_CONSUMER_WORKFLOW_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "entity relation sample references an unknown consumer workflow",
                    &[
                        ("sample_id", sample.sample_id.clone()),
                        ("workflow_id", workflow_id.clone()),
                    ],
                ));
            }
        }
        let entity_ids = hala_text_json_object_string_set(&sample.entities_json, "entity_id");
        let relation_ids =
            hala_text_json_object_string_set(&sample.relations_json, "relation_id");
        for entity in hala_text_json_array_items(&sample.entities_json) {
            let canonical_term_id =
                hala_text_json_string_field(entity, "canonical_term_id").unwrap_or_default();
            if !canonical_term_id.is_empty() && !term_ids.contains(canonical_term_id.as_str()) {
                diagnostics.push(hala_text_workspace_diagnostic(
                    "HALA_TEXT_WORKSPACE_RELATION_TERM_MISSING",
                    HalaTextDiagnosticSeverity::Warning,
                    "entity relation sample references a missing canonical term",
                    &[
                        ("sample_id", sample.sample_id.clone()),
                        ("term_id", canonical_term_id),
                    ],
                ));
            }
        }
        for relation in hala_text_json_array_items(&sample.relations_json) {
            let relation_id =
                hala_text_json_string_field(relation, "relation_id").unwrap_or_default();
            for endpoint_key in ["head", "tail"] {
                let endpoint =
                    hala_text_json_string_field(relation, endpoint_key).unwrap_or_default();
                if !endpoint.is_empty() && !entity_ids.contains(endpoint.as_str()) {
                    diagnostics.push(hala_text_workspace_diagnostic(
                        "HALA_TEXT_WORKSPACE_RELATION_ENTITY_MISSING",
                        HalaTextDiagnosticSeverity::Warning,
                        "entity relation sample references a missing entity endpoint",
                        &[
                            ("sample_id", sample.sample_id.clone()),
                            ("relation_id", relation_id.clone()),
                            ("endpoint", endpoint),
                        ],
                    ));
                }
            }
        }
        let declared_entity_ids: HashSet<&str> =
            sample.entity_ids.iter().map(|item| item.as_str()).collect();
        if entity_ids.len() != declared_entity_ids.len()
            || entity_ids
                .iter()
                .any(|entity_id| !declared_entity_ids.contains(entity_id.as_str()))
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_ENTITY_ID_SET_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample entity_ids do not match the entity table",
                &[("sample_id", sample.sample_id.clone())],
            ));
        }
        let declared_relation_ids: HashSet<&str> =
            sample.relation_ids.iter().map(|item| item.as_str()).collect();
        if relation_ids.len() != declared_relation_ids.len()
            || relation_ids
                .iter()
                .any(|relation_id| !declared_relation_ids.contains(relation_id.as_str()))
        {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_RELATION_ID_SET_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample relation_ids do not match the relation table",
                &[("sample_id", sample.sample_id.clone())],
            ));
        }
        let entity_count = hala_text_json_array_items(&sample.entities_json).len();
        if sample.entity_count != entity_count {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_ENTITY_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample entity_count does not match the entity table",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    ("entity_count", sample.entity_count.to_string()),
                    ("actual", entity_count.to_string()),
                ],
            ));
        }
        let relation_count = hala_text_json_array_items(&sample.relations_json).len();
        if sample.relation_count != relation_count {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_RELATION_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample relation_count does not match the relation table",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    ("relation_count", sample.relation_count.to_string()),
                    ("actual", relation_count.to_string()),
                ],
            ));
        }
        if sample.version_trace_count != sample.version_trace.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_VERSION_TRACE_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample version trace count does not match the version trace table",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    (
                        "version_trace_count",
                        sample.version_trace_count.to_string(),
                    ),
                    ("actual", sample.version_trace.len().to_string()),
                ],
            ));
        }
        if sample.diagnostic_trace_count != sample.diagnostics.len() {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_RELATION_DIAGNOSTIC_COUNT_MISMATCH",
                HalaTextDiagnosticSeverity::Warning,
                "entity relation sample diagnostic trace count does not match the diagnostic table",
                &[
                    ("sample_id", sample.sample_id.clone()),
                    (
                        "diagnostic_trace_count",
                        sample.diagnostic_trace_count.to_string(),
                    ),
                    ("actual", sample.diagnostics.len().to_string()),
                ],
            ));
        }
    }
}

pub fn hala_text_foundation_workspace_entry() -> HalaTextFoundationWorkspaceEntry {
    let packet = hala_text_foundation_packet();
    let mut diagnostics = Vec::new();
    let corpus_catalog = hala_text_corpus_catalog().to_vec();
    let literature_tasks = hala_text_literature_parsing_task_sheet().to_vec();
    let term_glossary = hala_text_term_alias_glossary().to_vec();
    let relation_samples = hala_text_entity_relation_sample_set().to_vec();
    let integration_targets: Vec<String> = packet
        .integration_targets
        .iter()
        .map(|item| (*item).to_string())
        .collect();
    let asset_paths: Vec<String> = packet
        .asset_paths
        .iter()
        .map(|item| (*item).to_string())
        .collect();

    if !packet
        .public_capabilities
        .contains(&HALA_TEXT_WORKSPACE_OBJECT_KIND)
    {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_CAPABILITY_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "foundation packet does not declare the workspace entry public capability",
            &[("capability_id", HALA_TEXT_WORKSPACE_OBJECT_KIND.to_string())],
        ));
    }

    if integration_targets.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_TARGETS_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "workspace entry is missing unified integration targets",
            &[(
                "entry_id",
                HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID.to_string(),
            )],
        ));
    }

    if asset_paths.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_ASSET_PATHS_MISSING",
            HalaTextDiagnosticSeverity::Error,
            "workspace entry is missing frozen asset paths",
            &[(
                "entry_id",
                HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID.to_string(),
            )],
        ));
    }

    if packet.documentation_assets.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_DOCUMENTATION_ASSETS_MISSING",
            HalaTextDiagnosticSeverity::Warning,
            "workspace entry is missing documentation assets required for freeze review",
            &[(
                "entry_id",
                HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID.to_string(),
            )],
        ));
    }

    if packet.stage_checklist.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_STAGE_CHECKLIST_MISSING",
            HalaTextDiagnosticSeverity::Warning,
            "workspace entry is missing the frozen stage checklist",
            &[(
                "entry_id",
                HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID.to_string(),
            )],
        ));
    }

    if packet.lexical_trace_samples.is_empty() {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_LEXICAL_TRACE_SAMPLES_MISSING",
            HalaTextDiagnosticSeverity::Warning,
            "workspace entry is missing lexical trace samples required for reproducible diagnostics",
            &[("entry_id", HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID.to_string())],
        ));
    }

    for document in packet.documentation_assets {
        if !packet.asset_paths.contains(&document.asset_path) {
            diagnostics.push(hala_text_workspace_diagnostic(
                "HALA_TEXT_WORKSPACE_DOCUMENTATION_ASSET_NOT_INDEXED",
                HalaTextDiagnosticSeverity::Warning,
                "documentation asset is not included in the packet asset index",
                &[
                    ("document_id", document.document_id.to_string()),
                    ("asset_path", document.asset_path.to_string()),
                ],
            ));
        }
    }

    hala_text_workspace_audit_formal_assets(
        &packet,
        &corpus_catalog,
        &literature_tasks,
        &term_glossary,
        &relation_samples,
        &mut diagnostics,
    );

    let audit_passed = diagnostics
        .iter()
        .all(|item| item.severity == HalaTextDiagnosticSeverity::Info);
    let acceptance_evaluation = hala_text_evaluate_acceptance(true);
    let acceptance_case_reports = acceptance_evaluation.case_reports.clone();
    let acceptance_gate_reports = acceptance_evaluation.gate_reports.clone();
    let failing_gate_ids = acceptance_evaluation.failing_gate_ids.clone();

    if audit_passed && acceptance_evaluation.passed {
        diagnostics.push(hala_text_workspace_diagnostic(
            "HALA_TEXT_WORKSPACE_ENTRY_READY",
            HalaTextDiagnosticSeverity::Info,
            "text foundation workspace entry passed frozen asset audit and acceptance evidence",
            &[
                (
                    "entry_id",
                    HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID.to_string(),
                ),
                (
                    "formal_object_count",
                    packet.formal_objects.len().to_string(),
                ),
                ("asset_path_count", packet.asset_paths.len().to_string()),
                (
                    "acceptance_case_report_count",
                    acceptance_case_reports.len().to_string(),
                ),
                (
                    "acceptance_gate_report_count",
                    acceptance_gate_reports.len().to_string(),
                ),
            ],
        ));
    } else if !acceptance_evaluation.passed {
        diagnostics.extend(acceptance_evaluation.diagnostics.clone());
    }

    let passed = audit_passed && acceptance_evaluation.passed;

    HalaTextFoundationWorkspaceEntry {
        schema_version: HALA_TEXT_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_TEXT_OBJECT_VERSION_TAG,
        workspace_object_kind: HALA_TEXT_WORKSPACE_OBJECT_KIND,
        entry_id: HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID.to_string(),
        foundation_packet: packet,
        corpus_catalog,
        literature_tasks,
        term_glossary,
        relation_samples,
        formal_asset_return_paths: packet.formal_asset_return_paths,
        formal_objects: packet.formal_objects,
        documentation_assets: packet.documentation_assets,
        stage_checklist: packet.stage_checklist,
        lexical_trace_samples: packet.lexical_trace_samples,
        acceptance_evaluation,
        acceptance_case_reports,
        acceptance_gate_reports,
        failing_gate_ids,
        integration_targets,
        asset_paths,
        diagnostics,
        audit_passed,
        passed,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_edit_distance() {
        assert_eq!(edit_distance("kitten", "sitting"), 3);
    }
    #[test]
    fn test_lcs() {
        assert_eq!(lcs("ABCBDAB", "BDCAB"), "BCAB");
    }
    #[test]
    fn test_tokenize() {
        assert_eq!(tokenize("hello, world!"), vec!["hello", "world"]);
    }
    #[test]
    fn test_runtime_lexical_trace_emits_stable_token_inventory() {
        let trace = hala_text_rule_lexical_trace_utf8("Alpha 42,\nBeta", "doc.lexical");
        let surfaces: Vec<&str> = trace
            .tokens
            .iter()
            .map(|token| token.surface.as_str())
            .collect();

        assert_eq!(trace.trace_id, "doc.lexical.lexical_trace");
        assert_eq!(trace.token_count, 6);
        assert_eq!(trace.word_count, 2);
        assert_eq!(trace.number_count, 1);
        assert_eq!(trace.punctuation_count, 1);
        assert_eq!(trace.symbol_count, 0);
        assert_eq!(trace.separator_count, 2);
        assert_eq!(trace.line_count, 2);
        assert_eq!(trace.version_tag, HALA_TEXT_OBJECT_VERSION_TAG);
        assert_eq!(
            trace.rules_seen,
            vec![
                "word.ascii".to_string(),
                "separator.space".to_string(),
                "number.ascii".to_string(),
                "punct.ascii".to_string(),
                "separator.newline".to_string(),
            ]
        );
        assert_eq!(surfaces, vec!["Alpha", " ", "42", ",", "\n", "Beta"]);
        assert_eq!(trace.tokens[2].kind, HalaTextLexicalTokenKind::Number);
        assert_eq!(trace.tokens[5].line, 2);
        assert_eq!(trace.tokens[5].column, 1);
        assert_eq!(trace.diagnostics.len(), 1);
        assert_eq!(trace.diagnostics[0].code, "HALA_TEXT_LEXICAL_TRACE_READY");
        assert!(trace.diagnostics[0]
            .context
            .iter()
            .any(|entry| entry.key == "document_id" && entry.value == "doc.lexical"));
    }

    #[test]
    fn test_runtime_lexical_trace_handles_word_continuations_unicode_and_symbols() {
        let trace = hala_text_rule_lexical_trace_utf8(
            "O'Brien re-entry A/B \u{4F60}\u{597D} @ 3.14",
            "doc.mixed",
        );
        let surfaces: Vec<&str> = trace
            .tokens
            .iter()
            .map(|token| token.surface.as_str())
            .collect();

        assert_eq!(
            surfaces,
            vec![
                "O'Brien",
                " ",
                "re-entry",
                " ",
                "A/B",
                " ",
                "\u{4F60}\u{597D}",
                " ",
                "@",
                " ",
                "3.14",
            ]
        );
        assert_eq!(trace.word_count, 4);
        assert_eq!(trace.number_count, 1);
        assert_eq!(trace.symbol_count, 1);
        assert_eq!(trace.separator_count, 5);
        assert_eq!(
            trace.rules_seen,
            vec![
                "word.ascii".to_string(),
                "separator.space".to_string(),
                "word.utf8".to_string(),
                "symbol.ascii".to_string(),
                "number.ascii".to_string(),
            ]
        );
        assert_eq!(trace.tokens[6].kind, HalaTextLexicalTokenKind::Word);
        assert_eq!(trace.tokens[6].rule_id, "word.utf8");
        assert_eq!(trace.tokens[8].kind, HalaTextLexicalTokenKind::Symbol);
        assert_eq!(trace.tokens[10].kind, HalaTextLexicalTokenKind::Number);
    }

    #[test]
    fn test_runtime_lexical_trace_empty_input_stays_well_formed() {
        let trace = hala_text_rule_lexical_trace("");

        assert_eq!(trace.document_id, "text_document");
        assert_eq!(trace.trace_id, "text_document.lexical_trace");
        assert!(trace.tokens.is_empty());
        assert!(trace.rules_seen.is_empty());
        assert_eq!(trace.token_count, 0);
        assert_eq!(trace.line_count, 0);
        assert_eq!(trace.max_token_bytes, 0);
        assert_eq!(trace.diagnostics.len(), 1);
        assert!(trace.diagnostics[0]
            .context
            .iter()
            .any(|entry| entry.key == "token_count" && entry.value == "0"));
    }

    #[test]
    fn test_text_foundation_packet() {
        let packet = hala_text_foundation_packet();
        assert_eq!(packet.packet, HALA_TEXT_FOUNDATION_PACKET);
        assert_eq!(packet.frozen_objects, &HALA_TEXT_FROZEN_OBJECTS);
        assert!(packet.formal_objects.len() >= 5);
        assert_eq!(
            packet.packet_acceptance_case_ids,
            &HALA_TEXT_PACKET_ACCEPTANCE_CASE_IDS
        );
        assert_eq!(
            packet.supplemental_acceptance_case_ids,
            &HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_CASE_IDS
        );
        assert_eq!(
            packet.packet_acceptance_gate_ids,
            &HALA_TEXT_PACKET_ACCEPTANCE_GATE_IDS
        );
        assert_eq!(
            packet.supplemental_acceptance_gate_ids,
            &HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_GATE_IDS
        );
        assert_eq!(
            packet.packet_lexical_trace_ids,
            &HALA_TEXT_PACKET_LEXICAL_TRACE_IDS
        );
        assert_eq!(
            packet.supplemental_lexical_trace_ids,
            &HALA_TEXT_SUPPLEMENTAL_LEXICAL_TRACE_IDS
        );
        assert_eq!(
            packet.hardware_evaluation_lanes,
            &HALA_TEXT_HARDWARE_EVALUATION_LANES
        );
        assert!(packet
            .workflow_services
            .iter()
            .any(|item| item.workflow_id == "terminology_and_structure_parsing"));
        assert!(packet
            .shared_foundation_entries
            .iter()
            .any(|item| item.alignment_id == "numeric_special_core"));
        assert!(packet
            .acceptance_threshold_entries
            .iter()
            .any(|item| item.metric_id == "required_public_encodings"));
        assert!(packet
            .external_bridge_policy_entries
            .iter()
            .any(|item| item.policy_id == "replacement_plan_required"));
        assert!(packet.runtime_bindings.len() >= 5);
        assert!(packet
            .object_semantic_contracts
            .iter()
            .any(|item| item.object_id == "literature_parsing_task_sheet"
                && item.record_kind == "literature_parsing_task_sheet"));
        assert!(packet
            .public_capabilities
            .contains(&"encoding_detection_and_repair"));
        assert!(packet
            .public_capabilities
            .contains(&"text_cleaning_and_utf8_normalization"));
        assert!(packet
            .public_capabilities
            .contains(&"corpus_metadata_backbone"));
        assert!(packet
            .internal_validation_capabilities
            .contains(&"rule_lexical_analysis"));
        assert!(packet
            .internal_validation_capabilities
            .contains(&"pdf_epub_office_bridge_import"));
        assert!(packet
            .internal_validation_capabilities
            .contains(&"entity_relation_seeding"));
        assert!(packet
            .capability_commitments
            .iter()
            .any(|item| item.capability_id == "rule_lexical_analysis"));
        assert!(packet
            .capability_commitments
            .iter()
            .any(|item| item.capability_id == "entity_relation_seeding"));
        assert!(packet
            .promotion_milestones
            .iter()
            .any(|item| item.milestone_id == "promote.entity_relation_seeding.coord"));
        assert!(packet
            .dependency_alignments
            .iter()
            .any(|item| item.target_id == "huggingface_workflow_reference"));
        assert!(packet
            .documentation_assets
            .iter()
            .any(|item| item.coverage_tags.contains(&"public_samples")));
        assert!(packet
            .stage_checklist
            .iter()
            .any(|item| item.area == "shared_foundation"));
        assert_eq!(packet.lexical_trace_samples.len(), 4);
        assert_eq!(
            packet.lexical_trace_samples[0].trace_id,
            "corpus.research.review.v1.lexical_trace"
        );
        assert_eq!(
            packet.lexical_trace_samples[3].trace_id,
            "corpus.jats.metadata.v1.lexical_trace"
        );
        assert_eq!(packet.all_lexical_trace_samples.len(), 5);
        assert_eq!(
            packet.all_lexical_trace_samples[4].trace_id,
            "corpus.tei.metadata.v1.lexical_trace"
        );
        assert!(packet
            .lexical_trace_samples
            .iter()
            .any(|item| item.status == "internal_validation"));
        assert!(packet
            .asset_paths
            .iter()
            .any(|path| path.ends_with("text_corpus_catalog.jsonl")));
        for capability in packet
            .capability_commitments
            .iter()
            .filter(|item| item.commitment == HalaTextCommitmentLevel::PublicMainline)
        {
            assert!(packet.public_capabilities.contains(&capability.capability_id));
        }
        for capability in packet
            .capability_commitments
            .iter()
            .filter(|item| item.commitment == HalaTextCommitmentLevel::InternalValidation)
        {
            assert!(packet
                .internal_validation_capabilities
                .contains(&capability.capability_id));
        }
    }

    #[test]
    fn test_text_foundation_workspace_entry_aggregates_public_packet_surface() {
        let entry = hala_text_foundation_workspace_entry();
        let review_corpus = entry
            .corpus_catalog
            .iter()
            .find(|item| item.corpus_id == "corpus.research.review.v1")
            .expect("review corpus should be materialized in workspace entry");
        let review_task = entry
            .literature_tasks
            .iter()
            .find(|item| item.task_id == "task.review.intake.001")
            .expect("review task should be materialized in workspace entry");
        let jats_task = entry
            .literature_tasks
            .iter()
            .find(|item| item.task_id == "task.review.jats.validation.001")
            .expect("jats bridge validation task should be materialized in workspace entry");
        let bm25_term = entry
            .term_glossary
            .iter()
            .find(|item| item.term_id == "term.bm25")
            .expect("bm25 term should be materialized in workspace entry");
        let review_sample = entry
            .relation_samples
            .iter()
            .find(|item| item.sample_id == "sample.review.001")
            .expect("review relation sample should be materialized in workspace entry");

        assert_eq!(entry.schema_version, HALA_TEXT_OBJECT_SCHEMA_VERSION);
        assert_eq!(entry.version_tag, HALA_TEXT_OBJECT_VERSION_TAG);
        assert_eq!(entry.workspace_object_kind, HALA_TEXT_WORKSPACE_OBJECT_KIND);
        assert_eq!(entry.entry_id, HALA_TEXT_FOUNDATION_WORKSPACE_ENTRY_ID);
        assert_eq!(entry.foundation_packet.packet, HALA_TEXT_FOUNDATION_PACKET);
        assert_eq!(entry.corpus_catalog.len(), 8);
        assert_eq!(entry.literature_tasks.len(), 6);
        assert_eq!(entry.term_glossary.len(), 5);
        assert_eq!(entry.relation_samples.len(), 3);
        assert_eq!(entry.acceptance_case_reports.len(), 4);
        assert_eq!(entry.acceptance_gate_reports.len(), 10);
        assert_eq!(entry.failing_gate_ids.len(), 0);
        assert!(entry.acceptance_evaluation.public_only);
        assert!(entry.acceptance_evaluation.passed);
        assert_eq!(entry.formal_asset_return_paths.len(), 5);
        assert_eq!(entry.formal_objects.len(), HALA_TEXT_FORMAL_OBJECTS.len());
        assert_eq!(
            entry.documentation_assets.len(),
            HALA_TEXT_DOCUMENTATION_ASSETS.len()
        );
        assert_eq!(entry.stage_checklist.len(), HALA_TEXT_STAGE_CHECKLIST.len());
        assert_eq!(
            entry.lexical_trace_samples.len(),
            HALA_TEXT_PACKET_LEXICAL_TRACE_SAMPLES.len()
        );
        assert_eq!(
            entry.integration_targets,
            HALA_TEXT_INTEGRATION_TARGETS
                .iter()
                .map(|item| (*item).to_string())
                .collect::<Vec<_>>()
        );
        assert!(entry
            .asset_paths
            .iter()
            .any(|path| path.ends_with("text_corpus_catalog.jsonl")));
        assert!(entry
            .documentation_assets
            .iter()
            .any(|item| item.document_id == "doc.text.corpus.catalog"));
        assert!(entry
            .formal_asset_return_paths
            .iter()
            .any(|item| item.return_target == "text_intake_report"));
        assert!(entry
            .formal_asset_return_paths
            .iter()
            .any(|item| item.return_target == "entity_relation_sample_set"));
        assert_eq!(
            entry
                .acceptance_case_reports
                .iter()
                .map(|report| report.case_id.as_str())
                .collect::<Vec<_>>(),
            HALA_TEXT_PACKET_ACCEPTANCE_CASE_IDS.to_vec()
        );
        assert_eq!(
            entry
                .acceptance_gate_reports
                .iter()
                .map(|report| report.gate_id.as_str())
                .collect::<Vec<_>>(),
            HALA_TEXT_PACKET_ACCEPTANCE_GATE_IDS
                .iter()
                .chain(HALA_TEXT_SUPPLEMENTAL_ACCEPTANCE_GATE_IDS.iter())
                .copied()
                .collect::<Vec<_>>()
        );
        assert!(entry
            .acceptance_case_reports
            .iter()
            .all(|report| report.passed));
        assert!(entry
            .acceptance_gate_reports
            .iter()
            .all(|report| report.passed));
        assert_eq!(review_corpus.format_kind, "txt");
        assert_eq!(review_corpus.encoding, "utf-8");
        assert!(review_corpus
            .workspace_views
            .contains(&"workspace_compare".to_string()));
        assert_eq!(review_task.scheduler_lane, "task_scheduler");
        assert!(review_task
            .template_ids
            .contains(&"template.review.txt".to_string()));
        assert!(jats_task
            .required_bridge_ids
            .iter()
            .any(|item| item == "bridge.xml_structure_probe"));
        assert!(entry
            .foundation_packet
            .external_bridge_plans
            .iter()
            .any(|item| item.bridge_id == "bridge.xml_structure_probe"));
        assert_eq!(bm25_term.revision, "bm25.r2");
        assert!(bm25_term.metadata_json.contains("\"owner_workflows\""));
        assert_eq!(review_sample.head_term_id, "term.bm25");
        assert_eq!(review_sample.relation_type, "supports_after");
        assert!(review_sample.entities_json.contains("\"entity_id\":\"e1\""));
        assert!(entry
            .stage_checklist
            .iter()
            .any(|item| item.area == "shared_foundation"));
        assert!(entry.audit_passed);
        assert!(entry.passed);
        assert_eq!(entry.diagnostics.len(), 1);
        assert_eq!(entry.diagnostics[0].code, "HALA_TEXT_WORKSPACE_ENTRY_READY");
        assert!(entry.diagnostics[0]
            .context
            .iter()
            .any(|item| item.key == "formal_object_count"
                && item.value == HALA_TEXT_FORMAL_OBJECTS.len().to_string()));
        assert!(entry.diagnostics[0]
            .context
            .iter()
            .any(|item| { item.key == "acceptance_gate_report_count" && item.value == "10" }));
    }

    #[test]
    fn test_text_acceptance_evaluation_exposes_case_and_gate_reports() {
        let evaluation = hala_text_evaluate_acceptance(true);
        let encoding_variants = evaluation
            .gate_reports
            .iter()
            .find(|report| report.gate_id == "gate.text.public_encoding_variants")
            .expect("encoding variant gate should be reported");
        let cp1252_case = evaluation
            .case_reports
            .iter()
            .find(|report| report.case_id == "csv_enterprise_knowledge_cp1252_rows")
            .expect("cp1252 acceptance case should be reported");
        let utf16_case = evaluation
            .case_reports
            .iter()
            .find(|report| report.case_id == "jsonl_paper_sections_utf16_stream")
            .expect("utf16 acceptance case should be reported");

        assert!(evaluation.passed);
        assert_eq!(evaluation.case_reports.len(), 4);
        assert_eq!(evaluation.gate_reports.len(), 10);
        assert_eq!(evaluation.failing_gate_ids.len(), 0);
        assert_eq!(encoding_variants.actual, 4.0);
        assert_eq!(cp1252_case.observed_encoding, "cp1252");
        assert_eq!(utf16_case.observed_encoding, "utf-16-le");
        assert_eq!(utf16_case.observed_record_count, 3);
        assert!(evaluation.gate_reports.iter().all(|report| report.passed));
    }

    #[test]
    fn test_workspace_audit_flags_missing_xml_bridge_declaration() {
        let packet = hala_text_foundation_packet();
        let corpus_catalog = hala_text_corpus_catalog().to_vec();
        let mut literature_tasks = hala_text_literature_parsing_task_sheet().to_vec();
        let term_glossary = hala_text_term_alias_glossary().to_vec();
        let relation_samples = hala_text_entity_relation_sample_set().to_vec();
        let mut diagnostics = Vec::new();
        let jats_task = literature_tasks
            .iter_mut()
            .find(|item| item.task_id == "task.review.jats.validation.001")
            .expect("jats bridge validation task should exist");

        jats_task.required_bridge_ids.clear();

        hala_text_workspace_audit_formal_assets(
            &packet,
            &corpus_catalog,
            &literature_tasks,
            &term_glossary,
            &relation_samples,
            &mut diagnostics,
        );

        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TASK_BRIDGE_DECLARATION_MISSING"
                && item.context.iter().any(|ctx| {
                    ctx.key == "task_id" && ctx.value == "task.review.jats.validation.001"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TASK_BRIDGE_DECLARATION_MISSING"
                && item.context.iter().any(|ctx| {
                    ctx.key == "missing_bridge_ids" && ctx.value == "bridge.xml_structure_probe"
                })
        }));
    }

    #[test]
    fn test_workspace_audit_flags_missing_text_intake_return_path() {
        let mut packet = hala_text_foundation_packet();
        let corpus_catalog = hala_text_corpus_catalog().to_vec();
        let literature_tasks = hala_text_literature_parsing_task_sheet().to_vec();
        let term_glossary = hala_text_term_alias_glossary().to_vec();
        let relation_samples = hala_text_entity_relation_sample_set().to_vec();
        let mut diagnostics = Vec::new();

        packet.formal_asset_return_paths = &HALA_TEXT_FORMAL_ASSET_RETURN_PATHS[1..];

        hala_text_workspace_audit_formal_assets(
            &packet,
            &corpus_catalog,
            &literature_tasks,
            &term_glossary,
            &relation_samples,
            &mut diagnostics,
        );

        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_RETURN_PATH_DRIFT"
                && item.context.iter().any(|ctx| {
                    ctx.key == "observed_return_targets"
                        && ctx.value.starts_with("text_corpus_catalog")
                })
        }));
    }

    #[test]
    fn test_workspace_audit_flags_corpus_catalog_contract_drift() {
        let packet = hala_text_foundation_packet();
        let mut corpus_catalog = hala_text_corpus_catalog().to_vec();
        let literature_tasks = hala_text_literature_parsing_task_sheet().to_vec();
        let term_glossary = hala_text_term_alias_glossary().to_vec();
        let relation_samples = hala_text_entity_relation_sample_set().to_vec();
        let mut diagnostics = Vec::new();
        let review_corpus = corpus_catalog
            .iter_mut()
            .find(|item| item.corpus_id == "corpus.research.review.v1")
            .expect("review corpus should exist");

        review_corpus.workspace_object_kind = "drifted_corpus_kind".to_string();
        review_corpus.acceptance_case_id = "missing.acceptance.case".to_string();
        review_corpus.acceptance_case_ids.clear();
        review_corpus.workflow_lanes.clear();
        review_corpus.metadata_fields.clear();
        review_corpus.integration_targets = vec!["unknown.target".to_string()];
        review_corpus.reuse_targets = vec!["missing.formal.object".to_string()];
        review_corpus.version_trace_count = 0;
        review_corpus.diagnostic_trace_count = 0;

        hala_text_workspace_audit_formal_assets(
            &packet,
            &corpus_catalog,
            &literature_tasks,
            &term_glossary,
            &relation_samples,
            &mut diagnostics,
        );

        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_OBJECT_KIND_MISMATCH"
                && item
                    .context
                    .iter()
                    .any(|ctx| ctx.key == "corpus_id" && ctx.value == "corpus.research.review.v1")
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_PRIMARY_CASE_MISSING"
                && item.context.iter().any(|ctx| {
                    ctx.key == "case_id" && ctx.value == "missing.acceptance.case"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_CASESET_MISMATCH"
                && item
                    .context
                    .iter()
                    .any(|ctx| ctx.key == "corpus_id" && ctx.value == "corpus.research.review.v1")
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_WORKFLOW_LANES_MISSING"
                && item
                    .context
                    .iter()
                    .any(|ctx| ctx.key == "corpus_id" && ctx.value == "corpus.research.review.v1")
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_METADATA_FIELDS_MISSING"
                && item
                    .context
                    .iter()
                    .any(|ctx| ctx.key == "corpus_id" && ctx.value == "corpus.research.review.v1")
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_INTEGRATION_TARGET_UNKNOWN"
                && item.context.iter().any(|ctx| {
                    ctx.key == "integration_target" && ctx.value == "unknown.target"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_REUSE_TARGET_UNKNOWN"
                && item.context.iter().any(|ctx| {
                    ctx.key == "reuse_target" && ctx.value == "missing.formal.object"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_VERSION_TRACE_COUNT_MISMATCH"
                && item
                    .context
                    .iter()
                    .any(|ctx| ctx.key == "actual" && ctx.value == "2")
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_CORPUS_DIAGNOSTIC_COUNT_MISMATCH"
                && item
                    .context
                    .iter()
                    .any(|ctx| ctx.key == "actual" && ctx.value == "1")
        }));
    }

    #[test]
    fn test_workspace_audit_flags_task_contract_drift() {
        let packet = hala_text_foundation_packet();
        let corpus_catalog = hala_text_corpus_catalog().to_vec();
        let mut literature_tasks = hala_text_literature_parsing_task_sheet().to_vec();
        let term_glossary = hala_text_term_alias_glossary().to_vec();
        let relation_samples = hala_text_entity_relation_sample_set().to_vec();
        let mut diagnostics = Vec::new();
        let review_task = literature_tasks
            .iter_mut()
            .find(|item| item.task_id == "task.review.intake.001")
            .expect("review intake task should exist");

        review_task.workflow_lanes =
            vec!["semantic_modeling_and_knowledge_extraction".to_string()];
        review_task.acceptance_case_ids.clear();
        review_task.required_outputs = vec!["missing.formal.object".to_string()];

        hala_text_workspace_audit_formal_assets(
            &packet,
            &corpus_catalog,
            &literature_tasks,
            &term_glossary,
            &relation_samples,
            &mut diagnostics,
        );

        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TASK_LANE_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "task_id" && ctx.value == "task.review.intake.001"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TASK_CASESET_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "case_id" && ctx.value == "txt_research_review_utf8"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TASK_OUTPUT_UNKNOWN"
                && item.context.iter().any(|ctx| {
                    ctx.key == "output" && ctx.value == "missing.formal.object"
                })
        }));
    }

    #[test]
    fn test_workspace_audit_flags_term_trace_and_alias_drift() {
        let packet = hala_text_foundation_packet();
        let corpus_catalog = hala_text_corpus_catalog().to_vec();
        let literature_tasks = hala_text_literature_parsing_task_sheet().to_vec();
        let mut term_glossary = hala_text_term_alias_glossary().to_vec();
        let relation_samples = hala_text_entity_relation_sample_set().to_vec();
        let mut diagnostics = Vec::new();
        let jats_term = term_glossary
            .iter_mut()
            .find(|item| item.term_id == "term.jats")
            .expect("jats term should exist");

        jats_term.primary_alias = "Drifted Alias".to_string();
        jats_term.alias_count = 7;
        jats_term.lineage_tags.clear();
        jats_term.version_trace_count = 0;

        hala_text_workspace_audit_formal_assets(
            &packet,
            &corpus_catalog,
            &literature_tasks,
            &term_glossary,
            &relation_samples,
            &mut diagnostics,
        );

        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TERM_PRIMARY_ALIAS_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "term_id" && ctx.value == "term.jats"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TERM_ALIAS_COUNT_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "term_id" && ctx.value == "term.jats"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TERM_LINEAGE_MISSING"
                && item.context.iter().any(|ctx| {
                    ctx.key == "term_id" && ctx.value == "term.jats"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_TERM_VERSION_TRACE_COUNT_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "term_id" && ctx.value == "term.jats"
                })
        }));
    }

    #[test]
    fn test_workspace_audit_flags_relation_trace_and_id_drift() {
        let packet = hala_text_foundation_packet();
        let corpus_catalog = hala_text_corpus_catalog().to_vec();
        let literature_tasks = hala_text_literature_parsing_task_sheet().to_vec();
        let term_glossary = hala_text_term_alias_glossary().to_vec();
        let mut relation_samples = hala_text_entity_relation_sample_set().to_vec();
        let mut diagnostics = Vec::new();
        let enterprise_sample = relation_samples
            .iter_mut()
            .find(|item| item.sample_id == "sample.enterprise.001")
            .expect("enterprise relation sample should exist");

        enterprise_sample.consumer_workflows.clear();
        enterprise_sample.entity_ids = vec!["e1".to_string()];
        enterprise_sample.relation_count = 1;
        enterprise_sample.diagnostic_trace_count = 0;

        hala_text_workspace_audit_formal_assets(
            &packet,
            &corpus_catalog,
            &literature_tasks,
            &term_glossary,
            &relation_samples,
            &mut diagnostics,
        );

        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_RELATION_CONSUMER_WORKFLOWS_MISSING"
                && item.context.iter().any(|ctx| {
                    ctx.key == "sample_id" && ctx.value == "sample.enterprise.001"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_RELATION_ENTITY_ID_SET_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "sample_id" && ctx.value == "sample.enterprise.001"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_RELATION_RELATION_COUNT_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "sample_id" && ctx.value == "sample.enterprise.001"
                })
        }));
        assert!(diagnostics.iter().any(|item| {
            item.code == "HALA_TEXT_WORKSPACE_RELATION_DIAGNOSTIC_COUNT_MISMATCH"
                && item.context.iter().any(|ctx| {
                    ctx.key == "sample_id" && ctx.value == "sample.enterprise.001"
                })
        }));
    }
}
