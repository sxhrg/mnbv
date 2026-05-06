use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write as _;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub const BIO_SEQUENCE_ACCEPTANCE_GATES_JSON: &str =
    include_str!("../../../src/hala/bioinformatics/assets/bio_sequence_acceptance_gates.json");
pub const BIO_SEQUENCE_ACCEPTANCE_SAMPLES_JSON: &str =
    include_str!("../../../src/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json");
pub const BIO_SEQUENCE_BINARY_BRIDGE_FIXTURES_JSON: &str = include_str!(
    "../../../src/hala/bioinformatics/assets/bio_sequence_binary_bridge_fixtures.json"
);
pub const BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON: &str =
    include_str!("../../../src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json");
pub const BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON: &str = include_str!(
    "../../../src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json"
);
pub const BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON: &str =
    include_str!("../../../src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json");

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceAssetManifestEntry {
    pub asset_name: &'static str,
    pub path: String,
    pub version: &'static str,
    pub sha256: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceAssetDiffEntry {
    pub asset_name: String,
    pub left_digest: String,
    pub right_digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceAssetComparison {
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<BioSequenceAssetDiffEntry>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct BioSequenceAcceptanceGate {
    pub gate_id: String,
    pub dimension: String,
    pub metric_id: String,
    pub comparator: String,
    pub threshold: f64,
    pub unit: String,
    pub evidence_assets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceAcceptanceSample {
    pub sample_id: String,
    pub title: String,
    pub scenario: String,
    pub format: String,
    pub molecule: String,
    pub workflow_role: String,
    pub is_public: bool,
    pub input_text: String,
    pub input_fixture_id: String,
    pub source_archive_record_id: String,
    pub expected_object_kind: String,
    pub expected_asset_kind: String,
    pub promoted_asset_kind: String,
    pub expected_record_count: u64,
    pub expected_total_bases: u64,
    pub expected_ambiguous_bases: u64,
    pub expected_bridge_required: bool,
    pub template_id: String,
    pub workflow_lanes: Vec<String>,
    pub gate_ids: Vec<String>,
    pub required_formal_outputs: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceDiagnostic {
    pub code: String,
    pub severity: String,
    pub message: String,
    pub context: BTreeMap<String, String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceAcceptanceSampleReport {
    pub sample_id: String,
    pub observed_object_kind: String,
    pub observed_asset_kind: String,
    pub observed_record_count: u64,
    pub observed_total_bases: u64,
    pub observed_ambiguous_bases: u64,
    pub observed_bridge_required: bool,
    pub passed: bool,
    pub diagnostics: Vec<BioSequenceDiagnostic>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct BioSequenceAcceptanceEvaluation {
    pub metrics: BTreeMap<String, f64>,
    pub sample_reports: Vec<BioSequenceAcceptanceSampleReport>,
    pub passed: bool,
    pub failing_gate_ids: Vec<String>,
    pub diagnostics: Vec<BioSequenceDiagnostic>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceFormalObject {
    pub object_id: String,
    pub display_name: String,
    pub asset_path: String,
    pub commitment: String,
    pub required_by_workflows: Vec<String>,
    pub integration_targets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceFormalAssetPack {
    pub pack_id: String,
    pub display_name: String,
    pub asset_path: String,
    pub commitment: String,
    pub required_by_workflows: Vec<String>,
    pub integration_targets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceWorkflowContract {
    pub workflow_id: String,
    pub display_name: String,
    pub required_objects: Vec<String>,
    pub outputs: Vec<String>,
    pub commitment: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceTemplateAsset {
    pub template_id: String,
    pub display_name: String,
    pub scenario: String,
    pub workflow_id: String,
    pub asset_path: String,
    pub commitment: String,
    pub reference_profile: String,
    pub workspace_object_kind: String,
    pub required_fields: Vec<String>,
    pub required_metadata: Vec<String>,
    pub version_trace_fields: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceExternalBridge {
    pub bridge_id: String,
    pub upstream: String,
    pub scope: String,
    pub commitment: String,
    pub replacement_plan: String,
    pub exit_condition: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequencePromotionRule {
    pub capability_id: String,
    pub current_commitment: String,
    pub target_commitment: String,
    pub target_stage: String,
    pub condition: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceStageDeliverable {
    pub deliverable_id: String,
    pub category: String,
    pub asset_path: String,
    pub stage: String,
    pub commitment: String,
    pub audience: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceArchiveRecord {
    pub record_id: String,
    pub display_name: String,
    pub scenario: String,
    pub workflow_ids: Vec<String>,
    pub object_kind: String,
    pub asset_kind: String,
    pub format: String,
    pub template_id: String,
    pub asset_path: String,
    pub commitment: String,
    pub source_sample_ids: Vec<String>,
    pub integration_targets: Vec<String>,
    pub archive_scope: Vec<String>,
    pub required_diagnostic_tags: Vec<String>,
    pub serialized_text: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceWorkflowAssetPack {
    pub pack_id: String,
    pub display_name: String,
    pub scenario: String,
    pub workflow_ids: Vec<String>,
    pub record_ids: Vec<String>,
    pub commitment: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequencePublicFormalOutputRecord {
    pub public_sample_id: String,
    pub display_name: String,
    pub object_kind: String,
    pub template_id: String,
    pub workflow_ids: Vec<String>,
    pub integration_targets: Vec<String>,
    pub archive_scope: Vec<String>,
    pub archive_asset_path: String,
    pub workspace_path: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequencePublicFormalOutputSample {
    pub sample_id: String,
    pub title: String,
    pub format_kind: String,
    pub molecule: String,
    pub workflow_role: String,
    pub expected_object_kind: String,
    pub expected_asset_kind: String,
    pub source_archive_record_id: String,
    pub expected_record_count: u64,
    pub expected_total_bases: u64,
    pub expected_ambiguous_bases: u64,
    pub expected_bridge_required: bool,
    pub template_id: String,
    pub workspace_path: String,
    pub workflow_lanes: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceWorkspaceEntry {
    pub entry_id: String,
    pub packet_id: String,
    pub public_sample_ids: Vec<String>,
    pub acceptance_sample_ids: Vec<String>,
    pub integration_targets: Vec<String>,
    pub asset_path: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequencePublicAcceptanceSampleReport {
    pub sample_id: String,
    pub observed_object_kind: String,
    pub observed_asset_kind: String,
    pub observed_record_count: u64,
    pub observed_total_bases: u64,
    pub observed_ambiguous_bases: u64,
    pub observed_bridge_required: bool,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct BioSequencePublicAcceptanceEvaluation {
    pub metrics: BTreeMap<String, f64>,
    pub sample_reports: Vec<BioSequencePublicAcceptanceSampleReport>,
    pub passed: bool,
    pub failing_gate_ids: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequencePublicWorkspaceEntry {
    pub entry_id: String,
    pub packet_id: String,
    pub public_sample_ids: Vec<String>,
    pub acceptance_sample_ids: Vec<String>,
    pub formal_output_inventory: Vec<BioSequencePublicFormalOutputRecord>,
    pub integration_targets: Vec<String>,
    pub asset_path: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct BioSequencePublicFoundationPacket {
    pub packet: String,
    pub stage: String,
    pub version_semantics: String,
    pub frozen_objects: Vec<String>,
    pub public_capabilities: Vec<String>,
    pub internal_validation_only_capabilities: Vec<String>,
    pub formal_objects: Vec<BioSequenceFormalObject>,
    pub workflows: Vec<BioSequenceWorkflowContract>,
    pub acceptance_gates: Vec<BioSequenceAcceptanceGate>,
    pub acceptance_samples: Vec<BioSequenceAcceptanceSample>,
    pub template_assets: Vec<BioSequenceTemplateAsset>,
    pub external_bridges: Vec<BioSequenceExternalBridge>,
    pub promotion_rules: Vec<BioSequencePromotionRule>,
    pub stage_deliverables: Vec<BioSequenceStageDeliverable>,
    pub asset_paths: Vec<String>,
    pub integration_targets: Vec<String>,
    pub shared_foundation_alignment: BTreeMap<String, String>,
    pub reference_alignment: BTreeMap<String, String>,
    pub handoff_contracts: BTreeMap<String, String>,
    pub hardware_evaluation_lanes: Vec<String>,
    pub degradation_paths: BTreeMap<String, String>,
    pub delivery_coverage: BioSequenceDeliveryCoverage,
    pub freeze_readiness_report: BioSequenceFreezeReadinessReport,
    pub stage_exit_criteria: Vec<String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct BioSequencePublicFoundationManifest {
    pub stage: String,
    pub foundation_packet: BioSequencePublicFoundationPacket,
    pub public_samples: Vec<BioSequenceAcceptanceSample>,
    pub acceptance_evaluation: BioSequencePublicAcceptanceEvaluation,
    pub workspace_entry: BioSequencePublicWorkspaceEntry,
    pub stage_deliverables: Vec<BioSequenceStageDeliverable>,
    pub workflows: Vec<BioSequenceWorkflowContract>,
    pub acceptance_gates: Vec<BioSequenceAcceptanceGate>,
    pub template_assets: Vec<BioSequenceTemplateAsset>,
    pub asset_manifest: Vec<BioSequenceAssetManifestEntry>,
    pub asset_inventory: BTreeMap<String, BTreeMap<String, String>>,
    pub asset_paths: Vec<String>,
    pub public_sample_ids: Vec<String>,
    pub delivery_coverage: BioSequenceDeliveryCoverage,
    pub freeze_readiness_report: BioSequenceFreezeReadinessReport,
    pub shared_foundation_alignment: BTreeMap<String, String>,
    pub reference_alignment: BTreeMap<String, String>,
    pub handoff_contracts: BTreeMap<String, String>,
    pub degradation_paths: BTreeMap<String, String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct BioSequenceDeliveryCoverage {
    pub functional: Vec<String>,
    pub performance: Vec<String>,
    pub diagnostic: Vec<String>,
    pub documentation: Vec<String>,
    pub template: Vec<String>,
    pub asset_archive: Vec<String>,
    pub public_sample: Vec<String>,
    pub public_capabilities: Vec<String>,
    pub internal_validation_capabilities: Vec<String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct BioSequenceFreezeReadinessReport {
    pub packet_id: String,
    pub stage: String,
    pub status: String,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub formal_object_count: usize,
    pub workflow_count: usize,
    pub stage_deliverable_count: usize,
    pub acceptance_sample_count: usize,
    pub public_sample_count: usize,
    pub archive_record_count: usize,
    pub workflow_asset_pack_count: usize,
    pub external_bridge_count: usize,
    pub promotion_rule_count: usize,
    pub shared_foundation_alignment_count: usize,
    pub integration_target_count: usize,
    pub public_capability_coverage_ratio: f64,
    pub internal_validation_coverage_ratio: f64,
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub stage_deliverable_coverage_ratio: f64,
    pub acceptance_sample_coverage_ratio: f64,
    pub public_sample_coverage_ratio: f64,
    pub archive_record_coverage_ratio: f64,
    pub workflow_asset_pack_coverage_ratio: f64,
    pub bridge_exit_coverage_ratio: f64,
    pub shared_foundation_alignment_ratio: f64,
    pub integration_target_coverage_ratio: f64,
    pub gate_statuses: BTreeMap<String, bool>,
    pub blocking_items: Vec<String>,
    pub promotion_ready: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct BioSequenceFoundationPacket {
    pub packet_id: String,
    pub stage: String,
    pub version_semantics: String,
    pub frozen_objects: Vec<String>,
    pub public_capabilities: Vec<String>,
    pub internal_validation_capabilities: Vec<String>,
    pub formal_objects: Vec<BioSequenceFormalObject>,
    pub formal_asset_packs: Vec<BioSequenceFormalAssetPack>,
    pub workflow_contracts: Vec<BioSequenceWorkflowContract>,
    pub acceptance_gates: Vec<BioSequenceAcceptanceGate>,
    pub acceptance_samples: Vec<BioSequenceAcceptanceSample>,
    pub template_assets: Vec<BioSequenceTemplateAsset>,
    pub archive_records: Vec<BioSequenceArchiveRecord>,
    pub workflow_asset_packs: Vec<BioSequenceWorkflowAssetPack>,
    pub external_bridges: Vec<BioSequenceExternalBridge>,
    pub promotion_rules: Vec<BioSequencePromotionRule>,
    pub stage_deliverables: Vec<BioSequenceStageDeliverable>,
    pub asset_manifest: Vec<BioSequenceAssetManifestEntry>,
    pub asset_paths: Vec<String>,
    pub integration_targets: Vec<String>,
    pub shared_foundation_alignment: BTreeMap<String, String>,
    pub reference_alignment: BTreeMap<String, String>,
    pub handoff_contracts: BTreeMap<String, String>,
    pub hardware_evaluation_lanes: Vec<String>,
    pub degradation_paths: BTreeMap<String, String>,
    pub stage_exit_criteria: Vec<String>,
    pub delivery_coverage: BioSequenceDeliveryCoverage,
    pub freeze_readiness_report: BioSequenceFreezeReadinessReport,
    pub workspace_entry: BioSequenceWorkspaceEntry,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct BioSequenceArchiveParsedPayload {
    observed_record_count: u64,
    observed_total_bases: u64,
    observed_ambiguous_bases: u64,
    diagnostic_tags: BTreeSet<String>,
    field_paths: BTreeSet<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct BioSequenceArchiveValidationResult {
    passed: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct BioSequenceBinaryBridgeFixture {
    fixture_id: String,
    format: String,
    encoding: String,
    payload_hex: String,
}

fn hala_bio_sequence_asset_file(name: &str) -> Option<&'static str> {
    match name {
        "bio_sequence_acceptance_gates" => Some("bio_sequence_acceptance_gates.json"),
        "bio_sequence_acceptance_samples" => Some("bio_sequence_acceptance_samples.json"),
        "bio_sequence_binary_bridge_fixtures" => Some("bio_sequence_binary_bridge_fixtures.json"),
        "bio_sequence_workspace_templates" => Some("bio_sequence_workspace_templates.json"),
        "bio_sequence_formal_asset_archive" => Some("bio_sequence_formal_asset_archive.json"),
        "bio_sequence_foundation_freeze_manifest" => {
            Some("bio_sequence_foundation_freeze_manifest.json")
        }
        _ => None,
    }
}

fn hala_bio_sequence_asset_name_by_file(file_name: &str) -> Option<&'static str> {
    match file_name {
        "bio_sequence_acceptance_gates.json" => Some("bio_sequence_acceptance_gates"),
        "bio_sequence_acceptance_samples.json" => Some("bio_sequence_acceptance_samples"),
        "bio_sequence_binary_bridge_fixtures.json" => Some("bio_sequence_binary_bridge_fixtures"),
        "bio_sequence_workspace_templates.json" => Some("bio_sequence_workspace_templates"),
        "bio_sequence_formal_asset_archive.json" => Some("bio_sequence_formal_asset_archive"),
        "bio_sequence_foundation_freeze_manifest.json" => {
            Some("bio_sequence_foundation_freeze_manifest")
        }
        _ => None,
    }
}

fn hala_bio_sequence_asset_root() -> PathBuf {
    let root =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../src/hala/bioinformatics/assets");
    root.canonicalize().unwrap_or(root)
}

fn hala_bio_sequence_asset_path_buf(name: &str) -> Option<PathBuf> {
    let file_name = hala_bio_sequence_asset_file(name)?;
    let path = hala_bio_sequence_asset_root().join(file_name);
    Some(path.canonicalize().unwrap_or(path))
}

fn hala_bio_sequence_rewrite_asset_reference(value: &str) -> String {
    let prefix = "src/hala/bioinformatics/assets/";
    if !value.starts_with(prefix) {
        return value.to_string();
    }

    let (asset_ref, fragment) = match value.split_once('#') {
        Some((left, right)) => (left, Some(right)),
        None => (value, None),
    };
    let Some(file_name) = Path::new(asset_ref)
        .file_name()
        .and_then(|name| name.to_str())
    else {
        return value.to_string();
    };
    let Some(asset_name) = hala_bio_sequence_asset_name_by_file(file_name) else {
        return value.to_string();
    };
    let Some(path) = hala_bio_sequence_asset_path_buf(asset_name) else {
        return value.to_string();
    };

    match fragment {
        Some(fragment) if !fragment.is_empty() => format!("{}#{fragment}", path.display()),
        _ => path.display().to_string(),
    }
}

fn hala_bio_sequence_json_string_field(text: &'static str, field: &str) -> Option<&'static str> {
    let needle = format!("\"{}\":", field);
    let start = text.find(&needle)?;
    let rest = &text[start + needle.len()..];
    let first_quote = rest.find('"')?;
    let after_quote = &rest[first_quote + 1..];
    let end_quote = after_quote.find('"')?;
    Some(&after_quote[..end_quote])
}

fn hala_bio_sequence_skip_ws(bytes: &[u8], mut index: usize) -> usize {
    while index < bytes.len() && bytes[index].is_ascii_whitespace() {
        index += 1;
    }
    index
}

fn hala_bio_sequence_extract_balanced_range(
    text: &str,
    start: usize,
    open: u8,
    close: u8,
) -> Option<(usize, usize)> {
    let bytes = text.as_bytes();
    let mut index = start;
    let mut depth = 0usize;
    let mut in_string = false;
    let mut escaped = false;

    if start >= bytes.len() || bytes[start] != open {
        return None;
    }

    while index < bytes.len() {
        let byte = bytes[index];
        if in_string {
            if escaped {
                escaped = false;
            } else if byte == b'\\' {
                escaped = true;
            } else if byte == b'"' {
                in_string = false;
            }
            index += 1;
            continue;
        }

        if byte == b'"' {
            in_string = true;
        } else if byte == open {
            depth += 1;
        } else if byte == close {
            depth -= 1;
            if depth == 0 {
                return Some((start, index + 1));
            }
        }
        index += 1;
    }

    None
}

fn hala_bio_sequence_parse_json_string(bytes: &[u8], mut index: usize) -> Option<(String, usize)> {
    let mut value = String::new();
    let mut escaped = false;

    if index >= bytes.len() || bytes[index] != b'"' {
        return None;
    }
    index += 1;

    while index < bytes.len() {
        let byte = bytes[index];
        if escaped {
            match byte {
                b'"' => value.push('"'),
                b'\\' => value.push('\\'),
                b'/' => value.push('/'),
                b'b' => value.push('\u{0008}'),
                b'f' => value.push('\u{000c}'),
                b'n' => value.push('\n'),
                b'r' => value.push('\r'),
                b't' => value.push('\t'),
                b'u' => {
                    if index + 4 >= bytes.len() {
                        return None;
                    }
                    let hex = std::str::from_utf8(&bytes[index + 1..index + 5]).ok()?;
                    let codepoint = u16::from_str_radix(hex, 16).ok()?;
                    value.push(char::from_u32(u32::from(codepoint))?);
                    index += 4;
                }
                _ => return None,
            }
            escaped = false;
            index += 1;
            continue;
        }

        if byte == b'\\' {
            escaped = true;
            index += 1;
            continue;
        }
        if byte == b'"' {
            return Some((value, index + 1));
        }

        value.push(byte as char);
        index += 1;
    }

    None
}

fn hala_bio_sequence_extract_named_value<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let needle = format!("\"{}\"", field);
    let bytes = text.as_bytes();
    let mut search_from = 0usize;

    while search_from < text.len() {
        let relative = text[search_from..].find(&needle)?;
        let key_start = search_from + relative + needle.len();
        let mut index = hala_bio_sequence_skip_ws(bytes, key_start);

        if index >= bytes.len() || bytes[index] != b':' {
            search_from = key_start;
            continue;
        }
        index = hala_bio_sequence_skip_ws(bytes, index + 1);
        if index >= bytes.len() {
            return None;
        }

        return match bytes[index] {
            b'{' => hala_bio_sequence_extract_balanced_range(text, index, b'{', b'}')
                .map(|(start, end)| &text[start..end]),
            b'[' => hala_bio_sequence_extract_balanced_range(text, index, b'[', b']')
                .map(|(start, end)| &text[start..end]),
            b'"' => {
                hala_bio_sequence_parse_json_string(bytes, index).map(|(_, end)| &text[index..end])
            }
            _ => {
                let mut end = index;
                while end < bytes.len()
                    && bytes[end] != b','
                    && bytes[end] != b'}'
                    && bytes[end] != b']'
                {
                    end += 1;
                }
                Some(text[index..end].trim())
            }
        };
    }

    None
}

fn hala_bio_sequence_extract_named_array<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let value = hala_bio_sequence_extract_named_value(text, field)?;
    if value.as_bytes().first().copied() == Some(b'[') {
        Some(value)
    } else {
        None
    }
}

fn hala_bio_sequence_extract_named_object<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let value = hala_bio_sequence_extract_named_value(text, field)?;
    if value.as_bytes().first().copied() == Some(b'{') {
        Some(value)
    } else {
        None
    }
}

fn hala_bio_sequence_json_string_field_owned(text: &str, field: &str) -> Option<String> {
    let value = hala_bio_sequence_extract_named_value(text, field)?;
    let bytes = value.as_bytes();
    let (parsed, _) = hala_bio_sequence_parse_json_string(bytes, 0)?;
    Some(parsed)
}

fn hala_bio_sequence_json_bool_field(text: &str, field: &str) -> Option<bool> {
    let value = hala_bio_sequence_extract_named_value(text, field)?.trim();
    match value {
        "true" => Some(true),
        "false" => Some(false),
        _ => None,
    }
}

fn hala_bio_sequence_json_u64_field(text: &str, field: &str) -> Option<u64> {
    hala_bio_sequence_extract_named_value(text, field)?
        .trim()
        .parse::<u64>()
        .ok()
}

fn hala_bio_sequence_json_f64_field(text: &str, field: &str) -> Option<f64> {
    hala_bio_sequence_extract_named_value(text, field)?
        .trim()
        .parse::<f64>()
        .ok()
}

fn hala_bio_sequence_json_string_array(text: &str) -> Option<Vec<String>> {
    let bytes = text.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_bio_sequence_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'"' {
            break;
        }
        let (value, next_index) = hala_bio_sequence_parse_json_string(bytes, index)?;
        values.push(value);
        index = next_index;
    }

    Some(values)
}

fn hala_bio_sequence_json_string_array_field(text: &str, field: &str) -> Option<Vec<String>> {
    let array = hala_bio_sequence_extract_named_array(text, field)?;
    hala_bio_sequence_json_string_array(array)
}

fn hala_bio_sequence_json_array_objects<'a>(text: &'a str) -> Vec<&'a str> {
    let bytes = text.as_bytes();
    let mut objects = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_bio_sequence_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'{' {
            break;
        }
        if let Some((start, end)) =
            hala_bio_sequence_extract_balanced_range(text, index, b'{', b'}')
        {
            objects.push(&text[start..end]);
            index = end;
            continue;
        }
        break;
    }

    objects
}

fn hala_bio_sequence_object_array<'a>(text: &'a str, field: &str) -> Vec<&'a str> {
    match hala_bio_sequence_extract_named_array(text, field) {
        Some(array_text) => hala_bio_sequence_json_array_objects(array_text),
        None => Vec::new(),
    }
}

fn hala_bio_sequence_json_string_map(text: &str) -> Option<BTreeMap<String, String>> {
    let bytes = text.as_bytes();
    let mut values = BTreeMap::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_bio_sequence_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'"' {
            break;
        }

        let (key, next_index) = hala_bio_sequence_parse_json_string(bytes, index)?;
        index = hala_bio_sequence_skip_ws(bytes, next_index);
        if index >= bytes.len() || bytes[index] != b':' {
            return None;
        }
        index = hala_bio_sequence_skip_ws(bytes, index + 1);
        let (value, next_index) = hala_bio_sequence_parse_json_string(bytes, index)?;
        values.insert(key, value);
        index = next_index;
    }

    Some(values)
}

fn hala_bio_sequence_json_map_field(text: &str, field: &str) -> BTreeMap<String, String> {
    match hala_bio_sequence_extract_named_object(text, field) {
        Some(object_text) => hala_bio_sequence_json_string_map(object_text).unwrap_or_default(),
        None => BTreeMap::new(),
    }
}

fn hala_bio_sequence_json_escape(text: &str) -> String {
    let mut escaped = String::with_capacity(text.len() + 8);
    for ch in text.chars() {
        match ch {
            '\\' => escaped.push_str("\\\\"),
            '"' => escaped.push_str("\\\""),
            '\n' => escaped.push_str("\\n"),
            '\r' => escaped.push_str("\\r"),
            '\t' => escaped.push_str("\\t"),
            _ => escaped.push(ch),
        }
    }
    escaped
}

fn hala_bio_sequence_json_bool(value: bool) -> &'static str {
    if value {
        "true"
    } else {
        "false"
    }
}

fn hala_bio_sequence_json_string_values<'a, I>(values: I) -> String
where
    I: IntoIterator<Item = &'a str>,
{
    let mut json = String::from("[");

    for (index, value) in values.into_iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(&mut json, "\"{}\"", hala_bio_sequence_json_escape(value));
    }

    json.push(']');
    json
}

fn hala_bio_sequence_json_string_map_owned(values: &BTreeMap<String, String>) -> String {
    let mut json = String::from("{");

    for (index, (key, value)) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": \"{}\"",
            hala_bio_sequence_json_escape(key),
            hala_bio_sequence_json_escape(value)
        );
    }

    json.push('}');
    json
}

fn hala_bio_sequence_json_bool_map_owned(values: &BTreeMap<String, bool>) -> String {
    let mut json = String::from("{");

    for (index, (key, value)) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": {}",
            hala_bio_sequence_json_escape(key),
            hala_bio_sequence_json_bool(*value)
        );
    }

    json.push('}');
    json
}

fn hala_bio_sequence_json_f64_map_owned(values: &BTreeMap<String, f64>) -> String {
    let mut json = String::from("{");

    for (index, (key, value)) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": {}",
            hala_bio_sequence_json_escape(key),
            value
        );
    }

    json.push('}');
    json
}

fn hala_bio_sequence_diagnostic_json(diagnostic: &BioSequenceDiagnostic) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"code\": \"{}\",\n",
            "  \"severity\": \"{}\",\n",
            "  \"message\": \"{}\",\n",
            "  \"context\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&diagnostic.code),
        hala_bio_sequence_json_escape(&diagnostic.severity),
        hala_bio_sequence_json_escape(&diagnostic.message),
        hala_bio_sequence_json_string_map_owned(&diagnostic.context),
    )
}

fn hala_bio_sequence_diagnostics_json(diagnostics: &[BioSequenceDiagnostic]) -> String {
    let mut json = String::from("[");

    for (index, diagnostic) in diagnostics.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(&hala_bio_sequence_diagnostic_json(diagnostic));
    }

    json.push(']');
    json
}

fn hala_bio_sequence_acceptance_sample_report_json(
    report: &BioSequenceAcceptanceSampleReport,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"sample_id\": \"{}\",\n",
            "  \"observed_object_kind\": \"{}\",\n",
            "  \"observed_asset_kind\": \"{}\",\n",
            "  \"observed_record_count\": {},\n",
            "  \"observed_total_bases\": {},\n",
            "  \"observed_ambiguous_bases\": {},\n",
            "  \"observed_bridge_required\": {},\n",
            "  \"passed\": {},\n",
            "  \"diagnostics\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&report.sample_id),
        hala_bio_sequence_json_escape(&report.observed_object_kind),
        hala_bio_sequence_json_escape(&report.observed_asset_kind),
        report.observed_record_count,
        report.observed_total_bases,
        report.observed_ambiguous_bases,
        hala_bio_sequence_json_bool(report.observed_bridge_required),
        hala_bio_sequence_json_bool(report.passed),
        hala_bio_sequence_diagnostics_json(&report.diagnostics),
    )
}

fn hala_bio_sequence_public_acceptance_sample_report_json(
    report: &BioSequenceAcceptanceSampleReport,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"sample_id\": \"{}\",\n",
            "  \"observed_object_kind\": \"{}\",\n",
            "  \"observed_asset_kind\": \"{}\",\n",
            "  \"observed_record_count\": {},\n",
            "  \"observed_total_bases\": {},\n",
            "  \"observed_ambiguous_bases\": {},\n",
            "  \"observed_bridge_required\": {},\n",
            "  \"passed\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&report.sample_id),
        hala_bio_sequence_json_escape(&report.observed_object_kind),
        hala_bio_sequence_json_escape(&report.observed_asset_kind),
        report.observed_record_count,
        report.observed_total_bases,
        report.observed_ambiguous_bases,
        hala_bio_sequence_json_bool(report.observed_bridge_required),
        hala_bio_sequence_json_bool(report.passed),
    )
}

fn hala_bio_sequence_acceptance_sample_reports_json(
    reports: &[BioSequenceAcceptanceSampleReport],
) -> String {
    let mut json = String::from("[");

    for (index, report) in reports.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(&hala_bio_sequence_acceptance_sample_report_json(report));
    }

    json.push(']');
    json
}

fn hala_bio_sequence_public_acceptance_sample_reports_json(
    reports: &[BioSequenceAcceptanceSampleReport],
) -> String {
    let mut json = String::from("[");

    for (index, report) in reports.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(&hala_bio_sequence_public_acceptance_sample_report_json(
            report,
        ));
    }

    json.push(']');
    json
}

fn hala_bio_sequence_acceptance_sample_json(sample: &BioSequenceAcceptanceSample) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"sample_id\": \"{}\",\n",
            "  \"title\": \"{}\",\n",
            "  \"scenario\": \"{}\",\n",
            "  \"format\": \"{}\",\n",
            "  \"molecule\": \"{}\",\n",
            "  \"workflow_role\": \"{}\",\n",
            "  \"is_public\": {},\n",
            "  \"input_text\": \"{}\",\n",
            "  \"input_fixture_id\": \"{}\",\n",
            "  \"source_archive_record_id\": \"{}\",\n",
            "  \"expected_object_kind\": \"{}\",\n",
            "  \"expected_asset_kind\": \"{}\",\n",
            "  \"promoted_asset_kind\": \"{}\",\n",
            "  \"expected_record_count\": {},\n",
            "  \"expected_total_bases\": {},\n",
            "  \"expected_ambiguous_bases\": {},\n",
            "  \"expected_bridge_required\": {},\n",
            "  \"template_id\": \"{}\",\n",
            "  \"workflow_lanes\": {},\n",
            "  \"gate_ids\": {},\n",
            "  \"required_formal_outputs\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&sample.sample_id),
        hala_bio_sequence_json_escape(&sample.title),
        hala_bio_sequence_json_escape(&sample.scenario),
        hala_bio_sequence_json_escape(&sample.format),
        hala_bio_sequence_json_escape(&sample.molecule),
        hala_bio_sequence_json_escape(&sample.workflow_role),
        hala_bio_sequence_json_bool(sample.is_public),
        hala_bio_sequence_json_escape(&sample.input_text),
        hala_bio_sequence_json_escape(&sample.input_fixture_id),
        hala_bio_sequence_json_escape(&sample.source_archive_record_id),
        hala_bio_sequence_json_escape(&sample.expected_object_kind),
        hala_bio_sequence_json_escape(&sample.expected_asset_kind),
        hala_bio_sequence_json_escape(&sample.promoted_asset_kind),
        sample.expected_record_count,
        sample.expected_total_bases,
        sample.expected_ambiguous_bases,
        hala_bio_sequence_json_bool(sample.expected_bridge_required),
        hala_bio_sequence_json_escape(&sample.template_id),
        hala_bio_sequence_json_string_values(sample.workflow_lanes.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(sample.gate_ids.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            sample.required_formal_outputs.iter().map(String::as_str)
        ),
    )
}

fn hala_bio_sequence_acceptance_samples_json(samples: &[BioSequenceAcceptanceSample]) -> String {
    let mut json = String::from("[");

    for (index, sample) in samples.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(&hala_bio_sequence_acceptance_sample_json(sample));
    }

    json.push(']');
    json
}

fn hala_bio_sequence_coverage_ratio(matched: usize, total: usize) -> f64 {
    if total == 0 {
        1.0
    } else {
        matched as f64 / total as f64
    }
}

fn hala_bio_sequence_sha256_hex(text: &str) -> String {
    const INITIAL: [u32; 8] = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab,
        0x5be0cd19,
    ];
    const K: [u32; 64] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2,
    ];

    fn rotr(value: u32, bits: u32) -> u32 {
        (value >> bits) | (value << (32 - bits))
    }

    let mut state = INITIAL;
    let mut data = text.as_bytes().to_vec();
    let bit_len = (data.len() as u64) * 8;

    data.push(0x80);
    while (data.len() % 64) != 56 {
        data.push(0);
    }
    data.extend_from_slice(&bit_len.to_be_bytes());

    for chunk in data.chunks_exact(64) {
        let mut schedule = [0u32; 64];
        let mut index = 0usize;
        while index < 16 {
            let base = index * 4;
            schedule[index] = u32::from_be_bytes([
                chunk[base],
                chunk[base + 1],
                chunk[base + 2],
                chunk[base + 3],
            ]);
            index += 1;
        }
        while index < 64 {
            let s0 = rotr(schedule[index - 15], 7)
                ^ rotr(schedule[index - 15], 18)
                ^ (schedule[index - 15] >> 3);
            let s1 = rotr(schedule[index - 2], 17)
                ^ rotr(schedule[index - 2], 19)
                ^ (schedule[index - 2] >> 10);
            schedule[index] = schedule[index - 16]
                .wrapping_add(s0)
                .wrapping_add(schedule[index - 7])
                .wrapping_add(s1);
            index += 1;
        }

        let mut a = state[0];
        let mut b = state[1];
        let mut c = state[2];
        let mut d = state[3];
        let mut e = state[4];
        let mut f = state[5];
        let mut g = state[6];
        let mut h = state[7];

        index = 0;
        while index < 64 {
            let sum1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            let choose = (e & f) ^ ((!e) & g);
            let temp1 = h
                .wrapping_add(sum1)
                .wrapping_add(choose)
                .wrapping_add(K[index])
                .wrapping_add(schedule[index]);
            let sum0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            let majority = (a & b) ^ (a & c) ^ (b & c);
            let temp2 = sum0.wrapping_add(majority);

            h = g;
            g = f;
            f = e;
            e = d.wrapping_add(temp1);
            d = c;
            c = b;
            b = a;
            a = temp1.wrapping_add(temp2);
            index += 1;
        }

        state[0] = state[0].wrapping_add(a);
        state[1] = state[1].wrapping_add(b);
        state[2] = state[2].wrapping_add(c);
        state[3] = state[3].wrapping_add(d);
        state[4] = state[4].wrapping_add(e);
        state[5] = state[5].wrapping_add(f);
        state[6] = state[6].wrapping_add(g);
        state[7] = state[7].wrapping_add(h);
    }

    let mut digest = String::with_capacity(64);
    for word in state {
        let _ = write!(&mut digest, "{word:08x}");
    }
    digest
}

fn hala_bio_sequence_asset_manifest_json() -> String {
    let manifest = hala_bio_sequence_asset_manifest();
    let mut json = String::from("[\n");

    for (index, entry) in manifest.iter().enumerate() {
        let suffix = if index + 1 == manifest.len() { "" } else { "," };
        let _ = write!(
            &mut json,
            "  {{\"asset_name\": \"{}\", \"path\": \"{}\", \"version\": \"{}\", \"sha256\": \"{}\"}}{}\n",
            hala_bio_sequence_json_escape(entry.asset_name),
            hala_bio_sequence_json_escape(&entry.path),
            hala_bio_sequence_json_escape(entry.version),
            hala_bio_sequence_json_escape(&entry.sha256),
            suffix,
        );
    }
    json.push(']');
    json.push('\n');
    json
}

pub fn hala_bio_sequence_asset_names() -> &'static [&'static str] {
    &[
        "bio_sequence_acceptance_gates",
        "bio_sequence_acceptance_samples",
        "bio_sequence_binary_bridge_fixtures",
        "bio_sequence_workspace_templates",
        "bio_sequence_formal_asset_archive",
        "bio_sequence_foundation_freeze_manifest",
    ]
}

pub fn hala_bio_sequence_asset(name: &str) -> Option<&'static str> {
    match name {
        "bio_sequence_acceptance_gates" => Some(BIO_SEQUENCE_ACCEPTANCE_GATES_JSON),
        "bio_sequence_acceptance_samples" => Some(BIO_SEQUENCE_ACCEPTANCE_SAMPLES_JSON),
        "bio_sequence_binary_bridge_fixtures" => Some(BIO_SEQUENCE_BINARY_BRIDGE_FIXTURES_JSON),
        "bio_sequence_workspace_templates" => Some(BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON),
        "bio_sequence_formal_asset_archive" => Some(BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON),
        "bio_sequence_foundation_freeze_manifest" => {
            Some(BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON)
        }
        _ => None,
    }
}

pub fn hala_bio_sequence_asset_path(name: &str) -> Option<String> {
    Some(
        hala_bio_sequence_asset_path_buf(name)?
            .display()
            .to_string(),
    )
}

pub fn hala_bio_sequence_asset_version(name: &str) -> Option<&'static str> {
    hala_bio_sequence_json_string_field(hala_bio_sequence_asset(name)?, "version")
}

pub fn hala_bio_sequence_asset_digest(name: &str) -> Option<String> {
    Some(hala_bio_sequence_sha256_hex(hala_bio_sequence_asset(name)?))
}

pub fn hala_bio_sequence_asset_manifest() -> Vec<BioSequenceAssetManifestEntry> {
    let mut manifest = Vec::new();
    for name in hala_bio_sequence_asset_names() {
        if let (Some(path), Some(version), Some(sha256)) = (
            hala_bio_sequence_asset_path(name),
            hala_bio_sequence_asset_version(name),
            hala_bio_sequence_asset_digest(name),
        ) {
            manifest.push(BioSequenceAssetManifestEntry {
                asset_name: name,
                path,
                version,
                sha256,
            });
        }
    }
    manifest
}

pub fn hala_bio_sequence_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_bio_sequence_asset_names() {
        if let Some(value) = hala_bio_sequence_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

pub fn hala_bio_sequence_acceptance_gates() -> Vec<BioSequenceAcceptanceGate> {
    hala_bio_sequence_object_array(BIO_SEQUENCE_ACCEPTANCE_GATES_JSON, "acceptance_gates")
        .into_iter()
        .filter_map(|object_text| {
            Some(BioSequenceAcceptanceGate {
                gate_id: hala_bio_sequence_json_string_field_owned(object_text, "gate_id")?,
                dimension: hala_bio_sequence_json_string_field_owned(object_text, "dimension")?,
                metric_id: hala_bio_sequence_json_string_field_owned(object_text, "metric_id")?,
                comparator: hala_bio_sequence_json_string_field_owned(object_text, "comparator")?,
                threshold: hala_bio_sequence_json_f64_field(object_text, "threshold")?,
                unit: hala_bio_sequence_json_string_field_owned(object_text, "unit")?,
                evidence_assets: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "evidence_assets",
                )
                .unwrap_or_default(),
            })
        })
        .collect()
}

pub fn hala_bio_sequence_acceptance_gate(gate_id: &str) -> Option<BioSequenceAcceptanceGate> {
    hala_bio_sequence_acceptance_gates()
        .into_iter()
        .find(|gate| gate.gate_id == gate_id)
}

pub fn hala_bio_sequence_acceptance_samples() -> Vec<BioSequenceAcceptanceSample> {
    hala_bio_sequence_object_array(BIO_SEQUENCE_ACCEPTANCE_SAMPLES_JSON, "acceptance_samples")
        .into_iter()
        .filter_map(|object_text| {
            Some(BioSequenceAcceptanceSample {
                sample_id: hala_bio_sequence_json_string_field_owned(object_text, "sample_id")?,
                title: hala_bio_sequence_json_string_field_owned(object_text, "title")?,
                scenario: hala_bio_sequence_json_string_field_owned(object_text, "scenario")?,
                format: hala_bio_sequence_json_string_field_owned(object_text, "format")?,
                molecule: hala_bio_sequence_json_string_field_owned(object_text, "molecule")?,
                workflow_role: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "workflow_role",
                )?,
                is_public: hala_bio_sequence_json_bool_field(object_text, "public")?,
                input_text: hala_bio_sequence_json_string_field_owned(object_text, "input_text")?,
                input_fixture_id: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "input_fixture_id",
                )
                .unwrap_or_default(),
                source_archive_record_id: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "source_archive_record_id",
                )
                .unwrap_or_default(),
                expected_object_kind: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "expected_object_kind",
                )?,
                expected_asset_kind: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "expected_asset_kind",
                )?,
                promoted_asset_kind: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "promoted_asset_kind",
                )?,
                expected_record_count: hala_bio_sequence_json_u64_field(
                    object_text,
                    "expected_record_count",
                )?,
                expected_total_bases: hala_bio_sequence_json_u64_field(
                    object_text,
                    "expected_total_bases",
                )?,
                expected_ambiguous_bases: hala_bio_sequence_json_u64_field(
                    object_text,
                    "expected_ambiguous_bases",
                )?,
                expected_bridge_required: hala_bio_sequence_json_bool_field(
                    object_text,
                    "expected_bridge_required",
                )?,
                template_id: hala_bio_sequence_json_string_field_owned(object_text, "template_id")?,
                workflow_lanes: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "workflow_lanes",
                )
                .unwrap_or_default(),
                gate_ids: hala_bio_sequence_json_string_array_field(object_text, "gate_ids")
                    .unwrap_or_default(),
                required_formal_outputs: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "required_formal_outputs",
                )
                .unwrap_or_default(),
            })
        })
        .collect()
}

pub fn hala_bio_sequence_acceptance_sample(sample_id: &str) -> Option<BioSequenceAcceptanceSample> {
    hala_bio_sequence_acceptance_samples()
        .into_iter()
        .find(|sample| sample.sample_id == sample_id)
}

pub fn hala_bio_sequence_acceptance_sample_ids() -> Vec<String> {
    hala_bio_sequence_foundation_packet_acceptance_samples()
        .into_iter()
        .map(|sample| sample.sample_id)
        .collect()
}

pub fn hala_bio_sequence_acceptance_sample_id_count() -> usize {
    hala_bio_sequence_acceptance_sample_ids().len()
}

pub fn hala_bio_sequence_acceptance_sample_id_get(index: usize) -> Option<String> {
    hala_bio_sequence_acceptance_sample_ids()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_acceptance_sample_id_find(sample_id: &str) -> Option<String> {
    if sample_id.is_empty() {
        return None;
    }

    hala_bio_sequence_acceptance_sample_ids()
        .into_iter()
        .find(|candidate| candidate == sample_id)
}

pub fn hala_bio_sequence_public_sample_ids() -> Vec<String> {
    let declared = hala_bio_sequence_json_string_array_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "public_sample_ids",
    )
    .unwrap_or_default();
    if !declared.is_empty() {
        return declared;
    }

    hala_bio_sequence_acceptance_samples()
        .into_iter()
        .filter(|sample| sample.is_public)
        .map(|sample| sample.sample_id)
        .collect()
}

pub fn hala_bio_sequence_public_sample_id_count() -> usize {
    hala_bio_sequence_public_sample_ids().len()
}

pub fn hala_bio_sequence_public_sample_id_get(index: usize) -> Option<String> {
    hala_bio_sequence_public_sample_ids().get(index).cloned()
}

pub fn hala_bio_sequence_public_sample_id_find(sample_id: &str) -> Option<String> {
    if sample_id.is_empty() {
        return None;
    }

    hala_bio_sequence_public_sample_ids()
        .into_iter()
        .find(|candidate| candidate == sample_id)
}

fn hala_bio_sequence_acceptance_samples_filtered(
    public_only: bool,
) -> Vec<BioSequenceAcceptanceSample> {
    let samples = hala_bio_sequence_acceptance_samples();
    if !public_only {
        return samples;
    }

    samples
        .into_iter()
        .filter(|sample| sample.is_public)
        .collect()
}

fn hala_bio_sequence_foundation_packet_acceptance_samples() -> Vec<BioSequenceAcceptanceSample> {
    hala_bio_sequence_acceptance_samples_filtered(true)
        .into_iter()
        .filter(|sample| sample.expected_object_kind == "sequence_batch")
        .collect()
}

fn hala_bio_sequence_workspace_public_samples() -> Vec<BioSequenceAcceptanceSample> {
    hala_bio_sequence_foundation_packet_acceptance_samples()
        .into_iter()
        .filter(|sample| sample.scenario != "proteome_reference_analysis")
        .collect()
}

pub fn hala_bio_sequence_formal_objects() -> Vec<BioSequenceFormalObject> {
    hala_bio_sequence_object_array(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "formal_objects",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(BioSequenceFormalObject {
            object_id: hala_bio_sequence_json_string_field_owned(object_text, "object_id")?,
            display_name: hala_bio_sequence_json_string_field_owned(object_text, "display_name")?,
            asset_path: hala_bio_sequence_rewrite_asset_reference(
                &hala_bio_sequence_json_string_field_owned(object_text, "asset_path")?,
            ),
            commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
            required_by_workflows: hala_bio_sequence_json_string_array_field(
                object_text,
                "required_by_workflows",
            )
            .unwrap_or_default(),
            integration_targets: hala_bio_sequence_json_string_array_field(
                object_text,
                "integration_targets",
            )
            .unwrap_or_default(),
        })
    })
    .collect()
}

pub fn hala_bio_sequence_formal_object(object_id: &str) -> Option<BioSequenceFormalObject> {
    hala_bio_sequence_formal_objects()
        .into_iter()
        .find(|object| object.object_id == object_id)
}

pub fn hala_bio_sequence_formal_asset_packs() -> Vec<BioSequenceFormalAssetPack> {
    hala_bio_sequence_object_array(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "formal_asset_packs",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(BioSequenceFormalAssetPack {
            pack_id: hala_bio_sequence_json_string_field_owned(object_text, "pack_id")?,
            display_name: hala_bio_sequence_json_string_field_owned(object_text, "display_name")?,
            asset_path: hala_bio_sequence_rewrite_asset_reference(
                &hala_bio_sequence_json_string_field_owned(object_text, "asset_path")?,
            ),
            commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
            required_by_workflows: hala_bio_sequence_json_string_array_field(
                object_text,
                "required_by_workflows",
            )
            .unwrap_or_default(),
            integration_targets: hala_bio_sequence_json_string_array_field(
                object_text,
                "integration_targets",
            )
            .unwrap_or_default(),
        })
    })
    .collect()
}

pub fn hala_bio_sequence_formal_asset_pack(pack_id: &str) -> Option<BioSequenceFormalAssetPack> {
    hala_bio_sequence_formal_asset_packs()
        .into_iter()
        .find(|pack| pack.pack_id == pack_id)
}

pub fn hala_bio_sequence_workflow_contracts() -> Vec<BioSequenceWorkflowContract> {
    hala_bio_sequence_object_array(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "workflows_served",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(BioSequenceWorkflowContract {
            workflow_id: hala_bio_sequence_json_string_field_owned(object_text, "workflow_id")?,
            display_name: hala_bio_sequence_json_string_field_owned(object_text, "display_name")?,
            required_objects: hala_bio_sequence_json_string_array_field(
                object_text,
                "required_objects",
            )
            .unwrap_or_default(),
            outputs: hala_bio_sequence_json_string_array_field(object_text, "outputs")
                .unwrap_or_default(),
            commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
        })
    })
    .collect()
}

pub fn hala_bio_sequence_workflow_contract(
    workflow_id: &str,
) -> Option<BioSequenceWorkflowContract> {
    hala_bio_sequence_workflow_contracts()
        .into_iter()
        .find(|workflow| workflow.workflow_id == workflow_id)
}

pub fn hala_bio_sequence_template_assets() -> Vec<BioSequenceTemplateAsset> {
    hala_bio_sequence_object_array(BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON, "template_assets")
        .into_iter()
        .filter_map(|object_text| {
            Some(BioSequenceTemplateAsset {
                template_id: hala_bio_sequence_json_string_field_owned(object_text, "template_id")?,
                display_name: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "display_name",
                )?,
                scenario: hala_bio_sequence_json_string_field_owned(object_text, "scenario")?,
                workflow_id: hala_bio_sequence_json_string_field_owned(object_text, "workflow_id")?,
                asset_path: hala_bio_sequence_rewrite_asset_reference(
                    &hala_bio_sequence_json_string_field_owned(object_text, "asset_path")?,
                ),
                commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
                reference_profile: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "reference_profile",
                )?,
                workspace_object_kind: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "workspace_object_kind",
                )?,
                required_fields: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "required_fields",
                )
                .unwrap_or_default(),
                required_metadata: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "required_metadata",
                )
                .unwrap_or_default(),
                version_trace_fields: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "version_trace_fields",
                )
                .unwrap_or_default(),
            })
        })
        .collect()
}

pub fn hala_bio_sequence_template_asset(template_id: &str) -> Option<BioSequenceTemplateAsset> {
    hala_bio_sequence_template_assets()
        .into_iter()
        .find(|template| template.template_id == template_id)
}

pub fn hala_bio_sequence_archive_records() -> Vec<BioSequenceArchiveRecord> {
    hala_bio_sequence_object_array(BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON, "archive_records")
        .into_iter()
        .filter_map(|object_text| {
            Some(BioSequenceArchiveRecord {
                record_id: hala_bio_sequence_json_string_field_owned(object_text, "record_id")?,
                display_name: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "display_name",
                )?,
                scenario: hala_bio_sequence_json_string_field_owned(object_text, "scenario")?,
                workflow_ids: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "workflow_ids",
                )
                .unwrap_or_default(),
                object_kind: hala_bio_sequence_json_string_field_owned(object_text, "object_kind")?,
                asset_kind: hala_bio_sequence_json_string_field_owned(object_text, "asset_kind")?,
                format: hala_bio_sequence_json_string_field_owned(object_text, "format")?,
                template_id: hala_bio_sequence_json_string_field_owned(object_text, "template_id")?,
                asset_path: hala_bio_sequence_rewrite_asset_reference(
                    &hala_bio_sequence_json_string_field_owned(object_text, "asset_path")?,
                ),
                commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
                source_sample_ids: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "source_sample_ids",
                )
                .unwrap_or_default(),
                integration_targets: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "integration_targets",
                )
                .unwrap_or_default(),
                archive_scope: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "archive_scope",
                )
                .unwrap_or_default(),
                required_diagnostic_tags: hala_bio_sequence_json_string_array_field(
                    object_text,
                    "required_diagnostic_tags",
                )
                .unwrap_or_default(),
                serialized_text: hala_bio_sequence_json_string_field_owned(
                    object_text,
                    "serialized_text",
                )?,
            })
        })
        .collect()
}

pub fn hala_bio_sequence_archive_record(record_id: &str) -> Option<BioSequenceArchiveRecord> {
    hala_bio_sequence_archive_records()
        .into_iter()
        .find(|record| record.record_id == record_id)
}

pub fn hala_bio_sequence_workflow_asset_packs() -> Vec<BioSequenceWorkflowAssetPack> {
    hala_bio_sequence_object_array(
        BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON,
        "workflow_asset_packs",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(BioSequenceWorkflowAssetPack {
            pack_id: hala_bio_sequence_json_string_field_owned(object_text, "pack_id")?,
            display_name: hala_bio_sequence_json_string_field_owned(object_text, "display_name")?,
            scenario: hala_bio_sequence_json_string_field_owned(object_text, "scenario")?,
            workflow_ids: hala_bio_sequence_json_string_array_field(object_text, "workflow_ids")
                .unwrap_or_default(),
            record_ids: hala_bio_sequence_json_string_array_field(object_text, "record_ids")
                .unwrap_or_default(),
            commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
        })
    })
    .collect()
}

pub fn hala_bio_sequence_workflow_asset_pack(
    pack_id: &str,
) -> Option<BioSequenceWorkflowAssetPack> {
    hala_bio_sequence_workflow_asset_packs()
        .into_iter()
        .find(|pack| pack.pack_id == pack_id)
}

pub fn hala_bio_sequence_external_bridges() -> Vec<BioSequenceExternalBridge> {
    hala_bio_sequence_object_array(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "external_bridges",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(BioSequenceExternalBridge {
            bridge_id: hala_bio_sequence_json_string_field_owned(object_text, "bridge_id")?,
            upstream: hala_bio_sequence_json_string_field_owned(object_text, "upstream")?,
            scope: hala_bio_sequence_json_string_field_owned(object_text, "scope")?,
            commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
            replacement_plan: hala_bio_sequence_json_string_field_owned(
                object_text,
                "replacement_plan",
            )?,
            exit_condition: hala_bio_sequence_json_string_field_owned(
                object_text,
                "exit_condition",
            )?,
        })
    })
    .collect()
}

pub fn hala_bio_sequence_external_bridge(bridge_id: &str) -> Option<BioSequenceExternalBridge> {
    hala_bio_sequence_external_bridges()
        .into_iter()
        .find(|bridge| bridge.bridge_id == bridge_id)
}

pub fn hala_bio_sequence_promotion_rules() -> Vec<BioSequencePromotionRule> {
    hala_bio_sequence_object_array(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "promotion_rules",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(BioSequencePromotionRule {
            capability_id: hala_bio_sequence_json_string_field_owned(object_text, "capability_id")?,
            current_commitment: hala_bio_sequence_json_string_field_owned(
                object_text,
                "current_commitment",
            )?,
            target_commitment: hala_bio_sequence_json_string_field_owned(
                object_text,
                "target_commitment",
            )?,
            target_stage: hala_bio_sequence_json_string_field_owned(object_text, "target_stage")?,
            condition: hala_bio_sequence_json_string_field_owned(object_text, "condition")?,
        })
    })
    .collect()
}

pub fn hala_bio_sequence_promotion_rule(capability_id: &str) -> Option<BioSequencePromotionRule> {
    hala_bio_sequence_promotion_rules()
        .into_iter()
        .find(|rule| rule.capability_id == capability_id)
}

pub fn hala_bio_sequence_stage_deliverables() -> Vec<BioSequenceStageDeliverable> {
    hala_bio_sequence_object_array(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "stage_deliverables",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(BioSequenceStageDeliverable {
            deliverable_id: hala_bio_sequence_json_string_field_owned(
                object_text,
                "deliverable_id",
            )?,
            category: hala_bio_sequence_json_string_field_owned(object_text, "category")?,
            asset_path: hala_bio_sequence_rewrite_asset_reference(
                &hala_bio_sequence_json_string_field_owned(object_text, "asset_path")?,
            ),
            stage: hala_bio_sequence_json_string_field_owned(object_text, "stage")?,
            commitment: hala_bio_sequence_json_string_field_owned(object_text, "commitment")?,
            audience: hala_bio_sequence_json_string_array_field(object_text, "audience")
                .unwrap_or_default(),
        })
    })
    .collect()
}

pub fn hala_bio_sequence_stage_deliverable(
    deliverable_id: &str,
) -> Option<BioSequenceStageDeliverable> {
    hala_bio_sequence_stage_deliverables()
        .into_iter()
        .find(|deliverable| deliverable.deliverable_id == deliverable_id)
}

pub fn hala_bio_sequence_public_capabilities() -> Vec<String> {
    hala_bio_sequence_json_string_array_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "public_capabilities",
    )
    .unwrap_or_default()
}

pub fn hala_bio_sequence_internal_validation_capabilities() -> Vec<String> {
    hala_bio_sequence_json_string_array_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "internal_validation_only_capabilities",
    )
    .unwrap_or_default()
}

pub fn hala_bio_sequence_integration_targets() -> Vec<String> {
    hala_bio_sequence_json_string_array_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "integration_targets",
    )
    .unwrap_or_default()
}

pub fn hala_bio_sequence_public_workspace_integration_targets() -> Vec<String> {
    hala_bio_sequence_integration_targets()
}

pub fn hala_bio_sequence_public_workspace_integration_target_count() -> usize {
    hala_bio_sequence_public_workspace_integration_targets().len()
}

pub fn hala_bio_sequence_public_workspace_integration_target_get(index: usize) -> Option<String> {
    hala_bio_sequence_public_workspace_integration_targets()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_public_workspace_integration_target_find(target: &str) -> Option<String> {
    if target.is_empty() {
        return None;
    }

    hala_bio_sequence_public_workspace_integration_targets()
        .into_iter()
        .find(|candidate| candidate == target)
}

pub fn hala_bio_sequence_shared_foundation_alignment() -> BTreeMap<String, String> {
    hala_bio_sequence_json_map_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "shared_foundation_alignment",
    )
}

pub fn hala_bio_sequence_reference_alignment() -> BTreeMap<String, String> {
    hala_bio_sequence_json_map_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "reference_alignment",
    )
}

pub fn hala_bio_sequence_handoff_contracts() -> BTreeMap<String, String> {
    hala_bio_sequence_json_map_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "handoff_contracts",
    )
}

pub fn hala_bio_sequence_degradation_paths() -> BTreeMap<String, String> {
    hala_bio_sequence_json_map_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "degradation_paths",
    )
}

fn hala_bio_sequence_context<const N: usize>(
    pairs: [(&str, String); N],
) -> BTreeMap<String, String> {
    let mut context = BTreeMap::new();
    for (key, value) in pairs {
        context.insert(key.to_string(), value);
    }
    context
}

fn hala_bio_sequence_warning(
    code: &str,
    message: &str,
    context: BTreeMap<String, String>,
) -> BioSequenceDiagnostic {
    BioSequenceDiagnostic {
        code: code.to_string(),
        severity: "warning".to_string(),
        message: message.to_string(),
        context,
    }
}

fn hala_bio_sequence_info(
    code: &str,
    message: &str,
    context: BTreeMap<String, String>,
) -> BioSequenceDiagnostic {
    BioSequenceDiagnostic {
        code: code.to_string(),
        severity: "info".to_string(),
        message: message.to_string(),
        context,
    }
}

fn hala_bio_sequence_route_contract(format_kind: &str) -> (&'static str, &'static str, bool) {
    match format_kind {
        "fasta" | "fastq" => ("sequence_batch", "sequence_batch", false),
        "sam" | "bam" | "cram" => ("raw_alignment", "unknown", true),
        "vcf" | "bcf" => ("raw_variant", "unknown", true),
        "fasta_index" | "gzip_index" => ("raw_index", "unknown", true),
        "sequence_index_repo" => (
            "sequence_index_repository",
            "sequence_index_repository",
            false,
        ),
        "sample_metadata_directory" => (
            "sample_metadata_directory",
            "sample_metadata_directory",
            false,
        ),
        "qc_report" => ("qc_report", "qc_report", false),
        "variant_result_package" => ("variant_result_package", "variant_result_package", false),
        _ => ("unknown", "unknown", false),
    }
}

fn hala_bio_sequence_is_allowed_base(molecule: &str, residue: char) -> bool {
    match molecule {
        "rna" => matches!(residue, 'A' | 'C' | 'G' | 'U'),
        "protein" => matches!(
            residue,
            'A' | 'B'
                | 'C'
                | 'D'
                | 'E'
                | 'F'
                | 'G'
                | 'H'
                | 'I'
                | 'K'
                | 'L'
                | 'M'
                | 'N'
                | 'P'
                | 'Q'
                | 'R'
                | 'S'
                | 'T'
                | 'V'
                | 'W'
                | 'Y'
        ),
        _ => matches!(residue, 'A' | 'C' | 'G' | 'T'),
    }
}

fn hala_bio_sequence_count_ambiguous(sequence: &str, molecule: &str) -> u64 {
    sequence
        .chars()
        .filter(|ch| !ch.is_ascii_whitespace())
        .map(|ch| ch.to_ascii_uppercase())
        .filter(|ch| !hala_bio_sequence_is_allowed_base(molecule, *ch))
        .count() as u64
}

fn hala_bio_sequence_sample_input_text(
    sample: &BioSequenceAcceptanceSample,
) -> Result<String, String> {
    if !sample.input_text.trim().is_empty() {
        return Ok(sample.input_text.clone());
    }
    if sample.source_archive_record_id.trim().is_empty() {
        return Ok(sample.input_text.clone());
    }

    let record =
        hala_bio_sequence_archive_record(&sample.source_archive_record_id).ok_or_else(|| {
            format!(
                "bio sample references a missing archive record: {}",
                sample.source_archive_record_id
            )
        })?;
    Ok(record.serialized_text)
}

fn hala_bio_sequence_binary_bridge_fixtures() -> Vec<BioSequenceBinaryBridgeFixture> {
    hala_bio_sequence_object_array(BIO_SEQUENCE_BINARY_BRIDGE_FIXTURES_JSON, "fixtures")
        .into_iter()
        .filter_map(|object_text| {
            Some(BioSequenceBinaryBridgeFixture {
                fixture_id: hala_bio_sequence_json_string_field_owned(object_text, "fixture_id")?,
                format: hala_bio_sequence_json_string_field_owned(object_text, "format")?,
                encoding: hala_bio_sequence_json_string_field_owned(object_text, "encoding")?,
                payload_hex: hala_bio_sequence_json_string_field_owned(object_text, "payload_hex")?,
            })
        })
        .collect()
}

fn hala_bio_sequence_binary_bridge_fixture(
    fixture_id: &str,
) -> Option<BioSequenceBinaryBridgeFixture> {
    hala_bio_sequence_binary_bridge_fixtures()
        .into_iter()
        .find(|fixture| fixture.fixture_id == fixture_id)
}

fn hala_bio_sequence_hex_nibble(value: u8) -> Option<u8> {
    match value {
        b'0'..=b'9' => Some(value - b'0'),
        b'a'..=b'f' => Some(value - b'a' + 10),
        b'A'..=b'F' => Some(value - b'A' + 10),
        _ => None,
    }
}

fn hala_bio_sequence_decode_hex(payload_hex: &str) -> Result<Vec<u8>, String> {
    let filtered: Vec<u8> = payload_hex
        .bytes()
        .filter(|byte| !byte.is_ascii_whitespace())
        .collect();
    if filtered.len() % 2 != 0 {
        return Err("binary fixture hex payload must contain an even number of digits".to_string());
    }

    let mut data = Vec::with_capacity(filtered.len() / 2);
    let mut index = 0usize;
    while index < filtered.len() {
        let high = hala_bio_sequence_hex_nibble(filtered[index])
            .ok_or_else(|| "binary fixture hex payload contains an invalid digit".to_string())?;
        let low = hala_bio_sequence_hex_nibble(filtered[index + 1])
            .ok_or_else(|| "binary fixture hex payload contains an invalid digit".to_string())?;
        data.push((high << 4) | low);
        index += 2;
    }
    Ok(data)
}

fn hala_bio_sequence_sample_input_bytes(
    sample: &BioSequenceAcceptanceSample,
) -> Result<Vec<u8>, String> {
    if !sample.input_fixture_id.trim().is_empty() {
        let fixture = hala_bio_sequence_binary_bridge_fixture(&sample.input_fixture_id)
            .ok_or_else(|| {
                format!(
                    "bio sample references a missing binary fixture: {}",
                    sample.input_fixture_id
                )
            })?;
        if fixture.encoding.to_ascii_lowercase() != "hex" {
            return Err(format!(
                "binary fixture {} uses an unsupported encoding",
                fixture.fixture_id
            ));
        }
        if fixture.format != sample.format {
            return Err(format!(
                "binary fixture {} is declared for format {} but sample {} expects {}",
                fixture.fixture_id, fixture.format, sample.sample_id, sample.format
            ));
        }
        return hala_bio_sequence_decode_hex(&fixture.payload_hex);
    }
    Ok(hala_bio_sequence_sample_input_text(sample)?.into_bytes())
}

fn hala_bio_sequence_read_u32_le(data: &[u8], offset: usize) -> Result<u32, String> {
    if offset + 4 > data.len() {
        return Err("binary fixture ended before a 32-bit field was complete".to_string());
    }
    Ok(u32::from_le_bytes([
        data[offset],
        data[offset + 1],
        data[offset + 2],
        data[offset + 3],
    ]))
}

fn hala_bio_sequence_read_i32_le(data: &[u8], offset: usize) -> Result<i32, String> {
    if offset + 4 > data.len() {
        return Err("binary fixture ended before a signed 32-bit field was complete".to_string());
    }
    Ok(i32::from_le_bytes([
        data[offset],
        data[offset + 1],
        data[offset + 2],
        data[offset + 3],
    ]))
}

fn hala_bio_sequence_read_u64_le(data: &[u8], offset: usize) -> Result<u64, String> {
    if offset + 8 > data.len() {
        return Err("binary fixture ended before a 64-bit field was complete".to_string());
    }
    Ok(u64::from_le_bytes([
        data[offset],
        data[offset + 1],
        data[offset + 2],
        data[offset + 3],
        data[offset + 4],
        data[offset + 5],
        data[offset + 6],
        data[offset + 7],
    ]))
}

fn hala_bio_sequence_decode_bam_base(code: u8) -> char {
    match code & 0x0F {
        1 => 'A',
        2 => 'C',
        4 => 'G',
        8 => 'T',
        15 => 'N',
        _ => 'N',
    }
}

fn hala_bio_sequence_decode_bam_sequence(
    data: &[u8],
    offset: usize,
    length: usize,
) -> Result<String, String> {
    let byte_count = (length + 1) / 2;
    if offset + byte_count > data.len() {
        return Err("bam fixture ended before the sequence payload was complete".to_string());
    }
    let mut sequence = String::with_capacity(length);
    for index in 0..length {
        let packed = data[offset + (index / 2)];
        let code = if (index & 1) == 0 {
            packed >> 4
        } else {
            packed & 0x0F
        };
        sequence.push(hala_bio_sequence_decode_bam_base(code));
    }
    Ok(sequence)
}

fn hala_bio_sequence_parse_fasta(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let text = hala_bio_sequence_sample_input_text(sample)?;
    let mut record_count = 0u64;
    let mut total_bases = 0u64;
    let mut ambiguous_bases = 0u64;
    let mut current = String::new();

    for raw_line in text.lines() {
        let line = raw_line.trim();
        if line.is_empty() {
            continue;
        }
        if line.starts_with('>') {
            if !current.is_empty() {
                record_count += 1;
                total_bases += current.len() as u64;
                ambiguous_bases += hala_bio_sequence_count_ambiguous(&current, &sample.molecule);
                current.clear();
            }
            continue;
        }
        current.push_str(line);
    }

    if !current.is_empty() {
        record_count += 1;
        total_bases += current.len() as u64;
        ambiguous_bases += hala_bio_sequence_count_ambiguous(&current, &sample.molecule);
    }

    if record_count == 0 {
        return Err("fasta sample does not contain any records".to_string());
    }
    Ok((record_count, total_bases, ambiguous_bases))
}

fn hala_bio_sequence_parse_fastq(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let text = hala_bio_sequence_sample_input_text(sample)?;
    let lines: Vec<&str> = text
        .lines()
        .map(str::trim_end)
        .filter(|line| !line.trim().is_empty())
        .collect();
    if lines.len() % 4 != 0 {
        return Err("fastq sample is not divisible into four-line records".to_string());
    }

    let mut record_count = 0u64;
    let mut total_bases = 0u64;
    let mut ambiguous_bases = 0u64;

    for chunk in lines.chunks(4) {
        let header = chunk[0];
        let sequence = chunk[1];
        let plus = chunk[2];
        let quality = chunk[3];
        if !header.starts_with('@') {
            return Err("fastq header line must start with '@'".to_string());
        }
        if !plus.starts_with('+') {
            return Err("fastq quality separator must start with '+'".to_string());
        }
        if sequence.len() != quality.len() {
            return Err("fastq sequence and quality lengths differ".to_string());
        }
        record_count += 1;
        total_bases += sequence.len() as u64;
        ambiguous_bases += hala_bio_sequence_count_ambiguous(sequence, &sample.molecule);
    }

    Ok((record_count, total_bases, ambiguous_bases))
}

fn hala_bio_sequence_parse_sam(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let text = hala_bio_sequence_sample_input_text(sample)?;
    let mut record_count = 0u64;
    let mut total_bases = 0u64;
    let mut ambiguous_bases = 0u64;
    let mut alignment_count = 0u64;

    for raw_line in text.lines() {
        let line = raw_line.trim();
        if line.is_empty() || line.starts_with('@') {
            continue;
        }
        alignment_count += 1;
        let fields: Vec<&str> = line.split('\t').collect();
        if fields.len() < 11 {
            return Err("sam sample record must expose at least eleven tab fields".to_string());
        }

        let sequence = fields[9].trim();
        let quality = fields[10].trim();
        if sequence.is_empty() || sequence == "*" {
            continue;
        }
        if quality != "*" && !quality.is_empty() && sequence.len() != quality.len() {
            return Err("sam sample sequence and quality lengths differ".to_string());
        }

        record_count += 1;
        total_bases += sequence.len() as u64;
        ambiguous_bases += hala_bio_sequence_count_ambiguous(sequence, &sample.molecule);
    }

    if record_count == 0 {
        if alignment_count > 0 {
            return Err("sam sample does not contain any sequence payload records".to_string());
        }
        return Err("sam sample does not contain any alignment records".to_string());
    }
    Ok((record_count, total_bases, ambiguous_bases))
}

fn hala_bio_sequence_parse_bam(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let data = hala_bio_sequence_sample_input_bytes(sample)?;
    if data.len() < 8 || &data[..4] != b"BAM\x01" {
        return Err("bam sample requires a BAMv1 magic header".to_string());
    }
    let header_length = hala_bio_sequence_read_u32_le(&data, 4)? as usize;
    let mut offset = 8usize;
    if offset + header_length > data.len() {
        return Err("bam sample header text overruns the payload".to_string());
    }
    offset += header_length;
    let reference_count = hala_bio_sequence_read_u32_le(&data, offset)? as usize;
    offset += 4;
    for _ in 0..reference_count {
        let name_length = hala_bio_sequence_read_u32_le(&data, offset)? as usize;
        offset += 4;
        if offset + name_length + 4 > data.len() {
            return Err("bam sample reference section is truncated".to_string());
        }
        offset += name_length;
        offset += 4;
    }

    let mut record_count = 0u64;
    let mut total_bases = 0u64;
    let mut ambiguous_bases = 0u64;
    while offset < data.len() {
        let block_size = hala_bio_sequence_read_u32_le(&data, offset)? as usize;
        offset += 4;
        if offset + block_size > data.len() {
            return Err("bam sample record block overruns the payload".to_string());
        }
        let block_end = offset + block_size;
        if offset + 32 > block_end {
            return Err("bam sample record core is truncated".to_string());
        }
        let read_name_length = data[offset + 8] as usize;
        let cigar_count = u16::from_le_bytes([data[offset + 12], data[offset + 13]]) as usize;
        let sequence_length = hala_bio_sequence_read_i32_le(&data, offset + 16)?;
        if sequence_length < 0 {
            return Err("bam sample sequence length must not be negative".to_string());
        }
        let sequence_length = sequence_length as usize;
        let mut record_offset = offset + 32;
        if record_offset + read_name_length > block_end {
            return Err("bam sample read name overruns the record block".to_string());
        }
        record_offset += read_name_length;
        let cigar_bytes = cigar_count
            .checked_mul(4)
            .ok_or_else(|| "bam sample cigar byte count overflowed".to_string())?;
        if record_offset + cigar_bytes > block_end {
            return Err("bam sample cigar payload overruns the record block".to_string());
        }
        record_offset += cigar_bytes;
        let sequence =
            hala_bio_sequence_decode_bam_sequence(&data, record_offset, sequence_length)?;
        record_offset += (sequence_length + 1) / 2;
        if record_offset + sequence_length > block_end {
            return Err("bam sample quality payload overruns the record block".to_string());
        }
        record_count += 1;
        total_bases += sequence_length as u64;
        ambiguous_bases += hala_bio_sequence_count_ambiguous(&sequence, &sample.molecule);
        offset = block_end;
    }
    Ok((record_count, total_bases, ambiguous_bases))
}

fn hala_bio_sequence_parse_vcf(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let text = hala_bio_sequence_sample_input_text(sample)?;
    let record_count = text
        .lines()
        .map(str::trim)
        .filter(|line| !line.is_empty() && !line.starts_with('#'))
        .count() as u64;
    if record_count == 0 {
        return Err("vcf sample does not contain any variant records".to_string());
    }
    Ok((record_count, 0, 0))
}

fn hala_bio_sequence_parse_cram(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let data = hala_bio_sequence_sample_input_bytes(sample)?;
    if data.len() < 26 || &data[..4] != b"CRAM" {
        return Err("cram sample requires a CRAM magic header and file identifier".to_string());
    }
    Ok((0, 0, 0))
}

fn hala_bio_sequence_parse_bcf(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let data = hala_bio_sequence_sample_input_bytes(sample)?;
    if data.len() < 9 || &data[..3] != b"BCF" {
        return Err("bcf sample requires a BCF magic header".to_string());
    }
    let header_length = hala_bio_sequence_read_u32_le(&data, 5)? as usize;
    let mut offset = 9usize;
    if header_length == 0 || offset + header_length > data.len() {
        return Err("bcf sample requires a complete embedded header block".to_string());
    }
    let mut header = &data[offset..offset + header_length];
    offset += header_length;
    if header.last() == Some(&0) {
        header = &header[..header.len() - 1];
    }
    if !header.windows(6).any(|window| window == b"#CHROM") {
        return Err("bcf sample requires an embedded #CHROM header line".to_string());
    }

    let mut record_count = 0u64;
    while offset < data.len() {
        let shared_length = hala_bio_sequence_read_u32_le(&data, offset)? as usize;
        let indiv_length = hala_bio_sequence_read_u32_le(&data, offset + 4)? as usize;
        offset += 8;
        let payload_length = shared_length
            .checked_add(indiv_length)
            .ok_or_else(|| "bcf sample record length overflowed".to_string())?;
        if offset + payload_length > data.len() {
            return Err("bcf sample record payload overruns the binary fixture".to_string());
        }
        offset += payload_length;
        record_count += 1;
    }
    if record_count == 0 {
        return Err("bcf sample does not contain any variant records".to_string());
    }
    Ok((record_count, 0, 0))
}

fn hala_bio_sequence_parse_fasta_index(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let text = hala_bio_sequence_sample_input_text(sample)?;
    let mut record_count = 0u64;
    let mut total_bases = 0u64;

    for raw_line in text.lines() {
        let line = raw_line.trim();
        if line.is_empty() {
            continue;
        }
        let fields: Vec<&str> = line.split('\t').collect();
        if fields.len() < 5 {
            return Err("fasta index sample line must expose at least five tab fields".to_string());
        }
        total_bases += fields[1]
            .trim()
            .parse::<u64>()
            .map_err(|_| "fasta index sample length field must be an integer".to_string())?;
        record_count += 1;
    }

    if record_count == 0 {
        return Err("fasta index sample does not contain any index records".to_string());
    }
    Ok((record_count, total_bases, 0))
}

fn hala_bio_sequence_parse_gzip_index(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    let data = hala_bio_sequence_sample_input_bytes(sample)?;
    if data.len() < 8 {
        return Err("gzip index sample requires a pair-count header".to_string());
    }
    let pair_count = hala_bio_sequence_read_u64_le(&data, 0)? as usize;
    let expected_size = 8usize
        .checked_add(
            pair_count
                .checked_mul(16)
                .ok_or_else(|| "gzip index pair section overflowed".to_string())?,
        )
        .ok_or_else(|| "gzip index payload size overflowed".to_string())?;
    if expected_size != data.len() {
        return Err("gzip index sample length does not match the declared pair count".to_string());
    }
    Ok((pair_count as u64, 0, 0))
}

fn hala_bio_sequence_archive_expected_magic(format_kind: &str) -> Result<&'static str, String> {
    match format_kind {
        "sample_metadata_directory" => Ok("#HALA-BIO-SAMPLE-METADATA\t1"),
        "qc_report" => Ok("#HALA-BIO-QC-REPORT\t1"),
        "sequence_index_repo" => Ok("#HALA-BIO-INDEX\t1"),
        "variant_result_package" => Ok("#HALA-BIO-VARIANT-PACKAGE\t1"),
        _ => Err(format!("unsupported archive format: {format_kind}")),
    }
}

fn hala_bio_sequence_parse_archive_u64(value: &str) -> Result<u64, String> {
    let text = value.trim();
    if text.is_empty() {
        return Ok(0);
    }
    if let Ok(parsed) = text.parse::<u64>() {
        return Ok(parsed);
    }
    let parsed = text
        .parse::<f64>()
        .map_err(|_| "archive numeric field is malformed".to_string())?;
    if !parsed.is_finite() || parsed < 0.0 {
        return Err("archive numeric field is malformed".to_string());
    }
    Ok(parsed.trunc() as u64)
}

fn hala_bio_sequence_archive_required_metadata_path(
    format_kind: &str,
    metadata_key: &str,
) -> String {
    if format_kind == "sample_metadata_directory"
        && matches!(
            metadata_key,
            "sample_id"
                | "subject_id"
                | "specimen_id"
                | "library_id"
                | "assay_name"
                | "platform_name"
                | "run_id"
                | "source_uri"
        )
    {
        return format!("records.{metadata_key}");
    }
    format!("metadata.{metadata_key}")
}

fn hala_bio_sequence_parse_archive_payload_text(
    format_kind: &str,
    serialized_text: &str,
) -> Result<BioSequenceArchiveParsedPayload, String> {
    let lines: Vec<&str> = serialized_text
        .lines()
        .map(str::trim_end)
        .filter(|line| !line.trim().is_empty())
        .collect();
    if lines.is_empty() {
        return Err("archive record does not include serialized text".to_string());
    }
    let expected_magic = hala_bio_sequence_archive_expected_magic(format_kind)?;
    if lines[0] != expected_magic {
        return Err("archive record magic header does not match the declared format".to_string());
    }

    let mut top_fields = BTreeMap::new();
    let mut metadata_values = BTreeMap::new();
    let mut diagnostic_tags = BTreeSet::new();
    let mut field_paths = BTreeSet::new();
    let mut sample_entries: BTreeMap<String, BTreeMap<String, String>> = BTreeMap::new();
    let mut record_count = 0u64;

    for line in lines.iter().skip(1) {
        let parts: Vec<&str> = line.split('\t').collect();
        let tag = parts.first().copied().unwrap_or("");

        match tag {
            "@metadata" => {
                if parts.len() != 3 {
                    return Err("metadata line is malformed".to_string());
                }
                metadata_values.insert(parts[1].to_string(), parts[2].to_string());
                field_paths.insert("metadata".to_string());
                field_paths.insert(format!("metadata.{}", parts[1]));
            }
            "@diagnostic" => {
                if parts.len() != 5 {
                    return Err("diagnostic line is malformed".to_string());
                }
                diagnostic_tags.insert(parts[3].to_string());
                field_paths.insert("diagnostics".to_string());
                field_paths.insert("diagnostics.timestamp_us".to_string());
            }
            "@record" => {
                if parts.len() != 9 {
                    return Err("sample metadata record line is malformed".to_string());
                }
                record_count += 1;
                field_paths.insert("records".to_string());
                for name in [
                    "sample_id",
                    "subject_id",
                    "specimen_id",
                    "library_id",
                    "assay_name",
                    "platform_name",
                    "run_id",
                    "source_uri",
                ] {
                    field_paths.insert(format!("records.{name}"));
                }
                sample_entries.entry(parts[1].to_string()).or_default();
            }
            "@entry" => {
                if parts.len() != 4 {
                    return Err("sample metadata entry line is malformed".to_string());
                }
                sample_entries
                    .entry(parts[1].to_string())
                    .or_default()
                    .insert(parts[2].to_string(), parts[3].to_string());
                field_paths.insert("records".to_string());
                field_paths.insert("records.entries.key".to_string());
                field_paths.insert("records.entries.value".to_string());
                field_paths.insert(format!("metadata.{}", parts[2]));
            }
            "@bucket" => {
                if parts.len() != 4 {
                    return Err("index bucket line is malformed".to_string());
                }
                field_paths.insert("buckets".to_string());
            }
            "@hit" => {
                if parts.len() != 3 {
                    return Err("index hit line is malformed".to_string());
                }
                field_paths.insert("hits".to_string());
            }
            _ => {
                if !tag.starts_with('@') || parts.len() != 2 {
                    return Err("archive line is malformed".to_string());
                }
                let field_name = tag.trim_start_matches('@');
                top_fields.insert(field_name.to_string(), parts[1].to_string());
                field_paths.insert(field_name.to_string());
            }
        }
    }

    let (observed_record_count, observed_total_bases, observed_ambiguous_bases) = match format_kind
    {
        "sample_metadata_directory" => {
            let total_bases = sample_entries
                .values()
                .map(|entries| {
                    entries
                        .get("total_bases")
                        .map(|value| hala_bio_sequence_parse_archive_u64(value))
                        .unwrap_or(Ok(0))
                })
                .collect::<Result<Vec<_>, _>>()?
                .into_iter()
                .sum();
            let ambiguous_bases = sample_entries
                .values()
                .map(|entries| {
                    entries
                        .get("ambiguous_bases")
                        .map(|value| hala_bio_sequence_parse_archive_u64(value))
                        .unwrap_or(Ok(0))
                })
                .collect::<Result<Vec<_>, _>>()?
                .into_iter()
                .sum();
            (record_count, total_bases, ambiguous_bases)
        }
        "qc_report" => (
            top_fields
                .get("total_records")
                .map(|value| hala_bio_sequence_parse_archive_u64(value))
                .unwrap_or(Ok(0))?,
            top_fields
                .get("total_bases")
                .map(|value| hala_bio_sequence_parse_archive_u64(value))
                .unwrap_or(Ok(0))?,
            top_fields
                .get("ambiguous_bases")
                .map(|value| hala_bio_sequence_parse_archive_u64(value))
                .unwrap_or(Ok(0))?,
        ),
        "sequence_index_repo" => (
            top_fields
                .get("sequence_count")
                .map(|value| hala_bio_sequence_parse_archive_u64(value))
                .unwrap_or(Ok(0))?,
            top_fields
                .get("total_bases")
                .map(|value| hala_bio_sequence_parse_archive_u64(value))
                .unwrap_or(Ok(0))?,
            0,
        ),
        "variant_result_package" => (
            metadata_values
                .get("variant_record_count")
                .map(|value| hala_bio_sequence_parse_archive_u64(value))
                .unwrap_or(Ok(0))?,
            0,
            0,
        ),
        _ => return Err(format!("unsupported archive format: {format_kind}")),
    };

    Ok(BioSequenceArchiveParsedPayload {
        observed_record_count,
        observed_total_bases,
        observed_ambiguous_bases,
        diagnostic_tags,
        field_paths,
    })
}

fn hala_bio_sequence_parse_sample(
    sample: &BioSequenceAcceptanceSample,
) -> Result<(u64, u64, u64), String> {
    match sample.format.as_str() {
        "fasta" => hala_bio_sequence_parse_fasta(sample),
        "fastq" => hala_bio_sequence_parse_fastq(sample),
        "sam" => hala_bio_sequence_parse_sam(sample),
        "bam" => hala_bio_sequence_parse_bam(sample),
        "cram" => hala_bio_sequence_parse_cram(sample),
        "fasta_index" => hala_bio_sequence_parse_fasta_index(sample),
        "gzip_index" => hala_bio_sequence_parse_gzip_index(sample),
        "vcf" => hala_bio_sequence_parse_vcf(sample),
        "bcf" => hala_bio_sequence_parse_bcf(sample),
        "sample_metadata_directory"
        | "qc_report"
        | "sequence_index_repo"
        | "variant_result_package" => {
            let parsed = hala_bio_sequence_parse_archive_payload_text(
                &sample.format,
                &hala_bio_sequence_sample_input_text(sample)?,
            )?;
            Ok((
                parsed.observed_record_count,
                parsed.observed_total_bases,
                parsed.observed_ambiguous_bases,
            ))
        }
        _ => Ok((0, 0, 0)),
    }
}

fn hala_bio_sequence_expected_template_object_kind(sample: &BioSequenceAcceptanceSample) -> &str {
    match sample.expected_object_kind.as_str() {
        "unknown" | "raw_alignment" | "raw_variant" | "raw_index" => {
            sample.promoted_asset_kind.as_str()
        }
        _ => sample.expected_object_kind.as_str(),
    }
}

fn hala_bio_sequence_evaluate_sample(
    sample: &BioSequenceAcceptanceSample,
) -> BioSequenceAcceptanceSampleReport {
    let mut diagnostics = Vec::new();
    let (observed_object_kind, observed_asset_kind, observed_bridge_required) =
        hala_bio_sequence_route_contract(&sample.format);
    let mut observed_record_count = 0u64;
    let mut observed_total_bases = 0u64;
    let mut observed_ambiguous_bases = 0u64;
    let mut passed = true;
    let template = hala_bio_sequence_template_asset(&sample.template_id);

    match hala_bio_sequence_parse_sample(sample) {
        Ok((record_count, total_bases, ambiguous_bases)) => {
            observed_record_count = record_count;
            observed_total_bases = total_bases;
            observed_ambiguous_bases = ambiguous_bases;
        }
        Err(error) => {
            passed = false;
            diagnostics.push(hala_bio_sequence_warning(
                "HALA_BIO_SAMPLE_PARSE_FAILED",
                &error,
                hala_bio_sequence_context([
                    ("sample_id", sample.sample_id.clone()),
                    ("format", sample.format.clone()),
                ]),
            ));
        }
    }

    if observed_object_kind != sample.expected_object_kind {
        passed = false;
        diagnostics.push(hala_bio_sequence_warning(
            "HALA_BIO_SAMPLE_OBJECT_MISMATCH",
            "bio sample routed to an unexpected formal object kind",
            hala_bio_sequence_context([
                ("sample_id", sample.sample_id.clone()),
                ("expected_object_kind", sample.expected_object_kind.clone()),
                ("observed_object_kind", observed_object_kind.to_string()),
            ]),
        ));
    }

    if observed_asset_kind != sample.expected_asset_kind {
        passed = false;
        diagnostics.push(hala_bio_sequence_warning(
            "HALA_BIO_SAMPLE_ASSET_KIND_MISMATCH",
            "bio sample routed to an unexpected asset kind",
            hala_bio_sequence_context([
                ("sample_id", sample.sample_id.clone()),
                ("expected_asset_kind", sample.expected_asset_kind.clone()),
                ("observed_asset_kind", observed_asset_kind.to_string()),
            ]),
        ));
    }

    if observed_bridge_required != sample.expected_bridge_required {
        passed = false;
        diagnostics.push(hala_bio_sequence_warning(
            "HALA_BIO_SAMPLE_BRIDGE_MISMATCH",
            "bio sample bridge expectation diverged from the frozen input route",
            hala_bio_sequence_context([
                ("sample_id", sample.sample_id.clone()),
                (
                    "expected_bridge_required",
                    sample.expected_bridge_required.to_string(),
                ),
                (
                    "observed_bridge_required",
                    observed_bridge_required.to_string(),
                ),
            ]),
        ));
    }

    if observed_record_count != sample.expected_record_count {
        passed = false;
        diagnostics.push(hala_bio_sequence_warning(
            "HALA_BIO_SAMPLE_RECORD_COUNT_MISMATCH",
            "bio sample record count does not match the frozen expectation",
            hala_bio_sequence_context([
                ("sample_id", sample.sample_id.clone()),
                (
                    "expected_record_count",
                    sample.expected_record_count.to_string(),
                ),
                ("observed_record_count", observed_record_count.to_string()),
            ]),
        ));
    }

    if observed_total_bases != sample.expected_total_bases {
        passed = false;
        diagnostics.push(hala_bio_sequence_warning(
            "HALA_BIO_SAMPLE_TOTAL_BASES_MISMATCH",
            "bio sample total base count does not match the frozen expectation",
            hala_bio_sequence_context([
                ("sample_id", sample.sample_id.clone()),
                (
                    "expected_total_bases",
                    sample.expected_total_bases.to_string(),
                ),
                ("observed_total_bases", observed_total_bases.to_string()),
            ]),
        ));
    }

    if observed_ambiguous_bases != sample.expected_ambiguous_bases {
        passed = false;
        diagnostics.push(hala_bio_sequence_warning(
            "HALA_BIO_SAMPLE_AMBIGUOUS_BASES_MISMATCH",
            "bio sample ambiguous-base count does not match the frozen expectation",
            hala_bio_sequence_context([
                ("sample_id", sample.sample_id.clone()),
                (
                    "expected_ambiguous_bases",
                    sample.expected_ambiguous_bases.to_string(),
                ),
                (
                    "observed_ambiguous_bases",
                    observed_ambiguous_bases.to_string(),
                ),
            ]),
        ));
    }

    match template {
        Some(template) => {
            let expected_template_object_kind =
                hala_bio_sequence_expected_template_object_kind(sample);
            if template.workspace_object_kind != expected_template_object_kind {
                passed = false;
                diagnostics.push(hala_bio_sequence_warning(
                    "HALA_BIO_SAMPLE_TEMPLATE_OBJECT_MISMATCH",
                    "bio sample template does not match the frozen object semantic",
                    hala_bio_sequence_context([
                        ("sample_id", sample.sample_id.clone()),
                        ("template_id", sample.template_id.clone()),
                        (
                            "expected_template_object_kind",
                            expected_template_object_kind.to_string(),
                        ),
                        (
                            "observed_template_object_kind",
                            template.workspace_object_kind.clone(),
                        ),
                    ]),
                ));
            }
            if !sample
                .workflow_lanes
                .iter()
                .any(|lane| lane == &template.workflow_id)
            {
                passed = false;
                diagnostics.push(hala_bio_sequence_warning(
                    "HALA_BIO_SAMPLE_TEMPLATE_WORKFLOW_MISMATCH",
                    "bio sample template workflow is not covered by the frozen workflow lanes",
                    hala_bio_sequence_context([
                        ("sample_id", sample.sample_id.clone()),
                        ("template_id", sample.template_id.clone()),
                        ("template_workflow_id", template.workflow_id.clone()),
                        ("workflow_lanes", sample.workflow_lanes.join(",")),
                    ]),
                ));
            }
        }
        None => {
            passed = false;
            diagnostics.push(hala_bio_sequence_warning(
                "HALA_BIO_SAMPLE_TEMPLATE_MISSING",
                "bio sample references a missing workspace template",
                hala_bio_sequence_context([
                    ("sample_id", sample.sample_id.clone()),
                    ("template_id", sample.template_id.clone()),
                ]),
            ));
        }
    }

    if passed {
        diagnostics.push(hala_bio_sequence_info(
            "HALA_BIO_SAMPLE_ACCEPTED",
            "bio sample passed the frozen input-route checks",
            hala_bio_sequence_context([
                ("sample_id", sample.sample_id.clone()),
                ("template_id", sample.template_id.clone()),
            ]),
        ));
    }

    BioSequenceAcceptanceSampleReport {
        sample_id: sample.sample_id.clone(),
        observed_object_kind: observed_object_kind.to_string(),
        observed_asset_kind: observed_asset_kind.to_string(),
        observed_record_count,
        observed_total_bases,
        observed_ambiguous_bases,
        observed_bridge_required,
        passed,
        diagnostics,
    }
}

fn hala_bio_sequence_archive_validation_results() -> Vec<BioSequenceArchiveValidationResult> {
    hala_bio_sequence_archive_records()
        .into_iter()
        .map(|record| {
            let passed = match (
                hala_bio_sequence_template_asset(&record.template_id),
                hala_bio_sequence_parse_archive_payload_text(
                    &record.format,
                    &record.serialized_text,
                ),
            ) {
                (Some(template), Ok(parsed)) => {
                    template.workspace_object_kind == record.object_kind
                        && record
                            .workflow_ids
                            .iter()
                            .any(|workflow| workflow == &template.workflow_id)
                        && template
                            .required_fields
                            .iter()
                            .all(|field_name| parsed.field_paths.contains(field_name))
                        && template.required_metadata.iter().all(|metadata_key| {
                            parsed.field_paths.contains(
                                &hala_bio_sequence_archive_required_metadata_path(
                                    &record.format,
                                    metadata_key,
                                ),
                            )
                        })
                        && template
                            .version_trace_fields
                            .iter()
                            .all(|field_name| parsed.field_paths.contains(field_name))
                        && record
                            .required_diagnostic_tags
                            .iter()
                            .all(|tag| parsed.diagnostic_tags.contains(tag))
                }
                _ => false,
            };
            BioSequenceArchiveValidationResult { passed }
        })
        .collect()
}

fn hala_bio_sequence_asset_path_exists(asset_path: &str) -> bool {
    let location = asset_path.split('#').next().unwrap_or(asset_path);
    Path::new(location).is_file()
}

fn hala_bio_sequence_formal_asset_metadata_completion_ratio() -> f64 {
    let formal_objects = hala_bio_sequence_formal_objects();
    if formal_objects.is_empty() {
        return 0.0;
    }

    let template_by_path: BTreeMap<String, BioSequenceTemplateAsset> =
        hala_bio_sequence_template_assets()
            .into_iter()
            .map(|template| (template.asset_path.clone(), template))
            .collect();

    let mut complete = 0usize;
    for formal_object in &formal_objects {
        let Some(template) = template_by_path.get(&formal_object.asset_path) else {
            continue;
        };
        if !hala_bio_sequence_asset_path_exists(&formal_object.asset_path) {
            continue;
        }
        if template.required_fields.is_empty()
            || template.required_metadata.is_empty()
            || template.version_trace_fields.is_empty()
        {
            continue;
        }
        complete += 1;
    }

    complete as f64 / formal_objects.len() as f64
}

fn hala_bio_sequence_formal_output_archive_ratio() -> f64 {
    let expected = [
        "sample_metadata_directory",
        "qc_report",
        "sequence_index_repository",
        "variant_result_package",
    ];
    let archived: BTreeSet<String> = hala_bio_sequence_archive_records()
        .into_iter()
        .filter(|record| {
            matches!(
                record.commitment.as_str(),
                "public_freeze" | "mainline_ready"
            )
        })
        .map(|record| record.asset_kind)
        .collect();
    hala_bio_sequence_coverage_ratio(
        expected
            .iter()
            .filter(|kind| archived.contains(**kind))
            .count(),
        expected.len(),
    )
}

fn hala_bio_sequence_formal_output_traceability_ratio() -> f64 {
    let reports = hala_bio_sequence_archive_validation_results();
    if reports.is_empty() {
        return 0.0;
    }
    reports.iter().filter(|report| report.passed).count() as f64 / reports.len() as f64
}

fn hala_bio_sequence_public_input_object_coverage_ratio(
    samples: &[BioSequenceAcceptanceSample],
    reports: &[BioSequenceAcceptanceSampleReport],
) -> f64 {
    let expected = [
        "sequence_batch",
        "sample_metadata_directory",
        "qc_report",
        "sequence_index_repository",
        "variant_result_package",
    ];
    let observed: BTreeSet<String> = samples
        .iter()
        .zip(reports.iter())
        .filter(|(sample, report)| sample.is_public && report.passed)
        .map(|(_, report)| report.observed_object_kind.clone())
        .collect();

    hala_bio_sequence_coverage_ratio(
        expected
            .iter()
            .filter(|kind| observed.contains(**kind))
            .count(),
        expected.len(),
    )
}

fn hala_bio_sequence_formal_route_archive_ratio(samples: &[BioSequenceAcceptanceSample]) -> f64 {
    let mut required_routes = BTreeSet::new();
    for sample in samples {
        if !(sample.is_public || sample.expected_bridge_required) {
            continue;
        }
        for output_kind in &sample.required_formal_outputs {
            if output_kind == "unknown" {
                continue;
            }
            required_routes.insert((sample.sample_id.clone(), output_kind.clone()));
        }
    }

    if required_routes.is_empty() {
        return 1.0;
    }

    let archived_routes: BTreeSet<(String, String)> = hala_bio_sequence_archive_records()
        .into_iter()
        .filter(|record| {
            matches!(
                record.commitment.as_str(),
                "public_freeze" | "mainline_ready"
            )
        })
        .flat_map(|record| {
            let asset_kind = record.asset_kind;
            record
                .source_sample_ids
                .into_iter()
                .map(move |sample_id| (sample_id, asset_kind.clone()))
        })
        .collect();

    hala_bio_sequence_coverage_ratio(
        required_routes
            .iter()
            .filter(|route| archived_routes.contains(*route))
            .count(),
        required_routes.len(),
    )
}

fn hala_bio_sequence_version_trace_completion_ratio() -> f64 {
    let templates = hala_bio_sequence_template_assets();
    if templates.is_empty() {
        return 0.0;
    }

    let mut complete = 0usize;
    for template in &templates {
        if !hala_bio_sequence_asset_path_exists(&template.asset_path) {
            continue;
        }
        if template.version_trace_fields.is_empty() {
            continue;
        }
        complete += 1;
    }

    complete as f64 / templates.len() as f64
}

fn hala_bio_sequence_bridge_scope_violations(
    samples: &[BioSequenceAcceptanceSample],
    reports: &[BioSequenceAcceptanceSampleReport],
) -> f64 {
    let documented_bridge_scope = !hala_bio_sequence_external_bridges().is_empty();
    let mut violations = 0usize;

    for (sample, report) in samples.iter().zip(reports.iter()) {
        if report.observed_bridge_required && !documented_bridge_scope {
            violations += 1;
        }
        if report.observed_bridge_required != sample.expected_bridge_required {
            violations += 1;
        }
    }

    violations as f64
}

fn hala_bio_sequence_medical_image_handoff_ready_ratio() -> f64 {
    match hala_bio_sequence_handoff_contracts()
        .get("medical_image_precision")
        .map(String::as_str)
    {
        Some("ready") => 1.0,
        _ => 0.0,
    }
}

fn hala_bio_sequence_normalize_lane_key(value: &str) -> String {
    let mut normalized = value.trim().to_ascii_lowercase();
    if let Some(trimmed) = normalized.strip_suffix("_fallback_plan") {
        normalized = trimmed.to_string();
    }
    normalized
}

fn hala_bio_sequence_hardware_degradation_path_ready_ratio() -> f64 {
    let lanes = hala_bio_sequence_json_string_array_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "hardware_evaluation_lanes",
    )
    .unwrap_or_default();
    if lanes.is_empty() {
        return 1.0;
    }

    let degradation_paths: BTreeMap<String, String> = hala_bio_sequence_degradation_paths()
        .into_iter()
        .map(|(key, value)| (hala_bio_sequence_normalize_lane_key(&key), value))
        .collect();

    let ready_count = lanes
        .iter()
        .filter(|lane| degradation_paths.contains_key(&hala_bio_sequence_normalize_lane_key(lane)))
        .count();
    ready_count as f64 / lanes.len() as f64
}

fn hala_bio_sequence_metric_passes(comparator: &str, actual: f64, threshold: f64) -> bool {
    match comparator {
        ">=" => actual >= threshold,
        "<=" => actual <= threshold,
        "==" => actual == threshold,
        _ => false,
    }
}

fn hala_bio_sequence_acceptance_evaluation_filtered(
    public_only: bool,
) -> BioSequenceAcceptanceEvaluation {
    let samples = hala_bio_sequence_acceptance_samples_filtered(public_only);
    let sample_reports: Vec<BioSequenceAcceptanceSampleReport> = samples
        .iter()
        .map(hala_bio_sequence_evaluate_sample)
        .collect();
    let public_reports: Vec<&BioSequenceAcceptanceSampleReport> = samples
        .iter()
        .zip(sample_reports.iter())
        .filter(|(sample, _)| sample.is_public)
        .map(|(_, report)| report)
        .collect();

    let public_case_pass_ratio = if public_reports.is_empty() {
        1.0
    } else {
        public_reports.iter().filter(|report| report.passed).count() as f64
            / public_reports.len() as f64
    };

    let mut metrics = BTreeMap::new();
    metrics.insert("public_case_pass_ratio".to_string(), public_case_pass_ratio);
    metrics.insert(
        "public_input_object_coverage_ratio".to_string(),
        hala_bio_sequence_public_input_object_coverage_ratio(&samples, &sample_reports),
    );
    metrics.insert(
        "formal_asset_metadata_completion".to_string(),
        hala_bio_sequence_formal_asset_metadata_completion_ratio(),
    );
    metrics.insert(
        "formal_output_archive_ratio".to_string(),
        hala_bio_sequence_formal_output_archive_ratio(),
    );
    metrics.insert(
        "formal_output_traceability_ratio".to_string(),
        hala_bio_sequence_formal_output_traceability_ratio(),
    );
    metrics.insert(
        "formal_route_archive_ratio".to_string(),
        hala_bio_sequence_formal_route_archive_ratio(&samples),
    );
    metrics.insert(
        "version_trace_completion".to_string(),
        hala_bio_sequence_version_trace_completion_ratio(),
    );
    metrics.insert(
        "max_bridge_scope_violations".to_string(),
        hala_bio_sequence_bridge_scope_violations(&samples, &sample_reports),
    );
    metrics.insert(
        "medical_image_handoff_ready_ratio".to_string(),
        hala_bio_sequence_medical_image_handoff_ready_ratio(),
    );
    metrics.insert(
        "hardware_degradation_path_ready_ratio".to_string(),
        hala_bio_sequence_hardware_degradation_path_ready_ratio(),
    );

    let mut failing_gate_ids = Vec::new();
    let mut diagnostics = Vec::new();
    for report in &sample_reports {
        diagnostics.extend(report.diagnostics.clone());
    }

    for gate in hala_bio_sequence_acceptance_gates() {
        let actual = *metrics.get(&gate.metric_id).unwrap_or(&0.0);
        let gate_passed = hala_bio_sequence_metric_passes(&gate.comparator, actual, gate.threshold);
        if !gate_passed {
            failing_gate_ids.push(gate.gate_id.clone());
        }
        diagnostics.push(if gate_passed {
            hala_bio_sequence_info(
                "HALA_BIO_ACCEPTANCE_GATE_PASSED",
                "bio foundation acceptance gate passed",
                hala_bio_sequence_context([
                    ("gate_id", gate.gate_id.clone()),
                    ("metric_id", gate.metric_id.clone()),
                    ("actual", actual.to_string()),
                    ("threshold", gate.threshold.to_string()),
                    ("comparator", gate.comparator.clone()),
                ]),
            )
        } else {
            hala_bio_sequence_warning(
                "HALA_BIO_ACCEPTANCE_GATE_FAILED",
                "bio foundation acceptance gate failed",
                hala_bio_sequence_context([
                    ("gate_id", gate.gate_id.clone()),
                    ("metric_id", gate.metric_id.clone()),
                    ("actual", actual.to_string()),
                    ("threshold", gate.threshold.to_string()),
                    ("comparator", gate.comparator.clone()),
                ]),
            )
        });
    }

    let passed = sample_reports.iter().all(|report| report.passed) && failing_gate_ids.is_empty();
    diagnostics.push(if passed {
        hala_bio_sequence_info(
            "HALA_BIO_ACCEPTANCE_SUITE_PASSED",
            "bio foundation acceptance suite passed",
            hala_bio_sequence_context([
                ("sample_count", sample_reports.len().to_string()),
                ("failing_gate_ids", String::new()),
            ]),
        )
    } else {
        hala_bio_sequence_warning(
            "HALA_BIO_ACCEPTANCE_SUITE_FAILED",
            "bio foundation acceptance suite failed",
            hala_bio_sequence_context([
                ("sample_count", sample_reports.len().to_string()),
                ("failing_gate_ids", failing_gate_ids.join(",")),
            ]),
        )
    });

    BioSequenceAcceptanceEvaluation {
        metrics,
        sample_reports,
        passed,
        failing_gate_ids,
        diagnostics,
    }
}

pub fn hala_bio_sequence_acceptance_evaluation() -> BioSequenceAcceptanceEvaluation {
    hala_bio_sequence_acceptance_evaluation_filtered(false)
}

pub fn hala_bio_sequence_public_acceptance_evaluation() -> BioSequenceAcceptanceEvaluation {
    hala_bio_sequence_acceptance_evaluation_filtered(true)
}

pub fn hala_bio_sequence_workspace_entry() -> BioSequenceWorkspaceEntry {
    let entry_id = hala_bio_sequence_json_string_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "workspace_entry_id",
    )
    .unwrap_or("workspace_entry.bio_sequence_foundation")
    .to_string();
    let packet_id =
        hala_bio_sequence_json_string_field(BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON, "packet")
            .unwrap_or("P25-BIO-SEQUENCE-FOUNDATION-001")
            .to_string();
    let asset_path = hala_bio_sequence_asset_path("bio_sequence_foundation_freeze_manifest")
        .map(|path| path.to_string())
        .unwrap_or_else(|| entry_id.clone());
    let public_sample_ids = hala_bio_sequence_workspace_public_samples()
        .into_iter()
        .map(|sample| sample.sample_id)
        .collect();
    let acceptance_sample_ids = hala_bio_sequence_foundation_packet_acceptance_samples()
        .into_iter()
        .map(|sample| sample.sample_id)
        .collect();

    BioSequenceWorkspaceEntry {
        entry_id,
        packet_id,
        public_sample_ids,
        acceptance_sample_ids,
        integration_targets: hala_bio_sequence_integration_targets(),
        asset_path,
    }
}

fn hala_bio_sequence_public_workspace_asset_path_from_packet(
    packet: &BioSequenceFoundationPacket,
) -> String {
    hala_bio_sequence_asset_path("bio_sequence_foundation_freeze_manifest").unwrap_or_else(|| {
        packet
            .workspace_entry
            .asset_path
            .split('#')
            .next()
            .unwrap_or(packet.workspace_entry.asset_path.as_str())
            .to_string()
    })
}

fn hala_bio_sequence_public_formal_output_workspace_path(
    public_sample_id: &str,
    object_kind: &str,
) -> String {
    let _ = object_kind;

    match public_sample_id {
        "genome_reference_fasta_public" => {
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public"
        }
        "genome_reads_fastq_public" => {
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public"
        }
        "transcriptome_reads_fastq_public" | "transcriptome_qc_report_public" => {
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public"
        }
        "protein_reference_fasta_public" | "protein_metadata_directory_public" => {
            "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public"
        }
        "sequence_index_repository_public" => {
            "project://bio_sequence_foundation/genome_variant_analysis/sequence_index_repository_public"
        }
        "variant_result_package_public" => {
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public"
        }
        _ => "",
    }
    .to_string()
}

fn hala_bio_sequence_public_workspace_entry_from_packet(
    packet: &BioSequenceFoundationPacket,
) -> BioSequencePublicWorkspaceEntry {
    BioSequencePublicWorkspaceEntry {
        entry_id: packet.workspace_entry.entry_id.clone(),
        packet_id: packet.workspace_entry.packet_id.clone(),
        public_sample_ids: hala_bio_sequence_public_sample_ids(),
        acceptance_sample_ids: packet
            .acceptance_samples
            .iter()
            .map(|sample| sample.sample_id.clone())
            .collect(),
        formal_output_inventory: hala_bio_sequence_public_formal_output_inventory_from_packet(
            packet,
        ),
        integration_targets: packet.integration_targets.clone(),
        asset_path: hala_bio_sequence_public_workspace_asset_path_from_packet(packet),
    }
}

pub fn hala_bio_sequence_public_workspace_entry() -> BioSequencePublicWorkspaceEntry {
    let packet = hala_bio_sequence_foundation_packet();
    hala_bio_sequence_public_workspace_entry_from_packet(&packet)
}

pub fn hala_bio_sequence_public_workspace_entry_id() -> String {
    hala_bio_sequence_public_workspace_entry().entry_id
}

pub fn hala_bio_sequence_public_workspace_packet_id() -> String {
    hala_bio_sequence_public_workspace_entry().packet_id
}

pub fn hala_bio_sequence_public_workspace_asset_path() -> String {
    hala_bio_sequence_public_workspace_entry().asset_path
}

pub fn hala_bio_sequence_public_workspace_entry_public_sample_ids() -> Vec<String> {
    hala_bio_sequence_public_workspace_entry().public_sample_ids
}

pub fn hala_bio_sequence_public_workspace_entry_public_sample_id_count() -> usize {
    hala_bio_sequence_public_workspace_entry_public_sample_ids().len()
}

pub fn hala_bio_sequence_public_workspace_entry_public_sample_id_get(
    index: usize,
) -> Option<String> {
    hala_bio_sequence_public_workspace_entry_public_sample_ids()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_public_workspace_entry_public_sample_id_find(
    sample_id: &str,
) -> Option<String> {
    if sample_id.is_empty() {
        return None;
    }

    hala_bio_sequence_public_workspace_entry_public_sample_ids()
        .into_iter()
        .find(|candidate| candidate == sample_id)
}

pub fn hala_bio_sequence_public_workspace_entry_acceptance_sample_ids() -> Vec<String> {
    hala_bio_sequence_public_workspace_entry().acceptance_sample_ids
}

pub fn hala_bio_sequence_public_workspace_entry_acceptance_sample_id_count() -> usize {
    hala_bio_sequence_public_workspace_entry_acceptance_sample_ids().len()
}

pub fn hala_bio_sequence_public_workspace_entry_acceptance_sample_id_get(
    index: usize,
) -> Option<String> {
    hala_bio_sequence_public_workspace_entry_acceptance_sample_ids()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_public_workspace_entry_acceptance_sample_id_find(
    sample_id: &str,
) -> Option<String> {
    if sample_id.is_empty() {
        return None;
    }

    hala_bio_sequence_public_workspace_entry_acceptance_sample_ids()
        .into_iter()
        .find(|candidate| candidate == sample_id)
}

pub fn hala_bio_sequence_public_workspace_entry_formal_output_inventory(
) -> Vec<BioSequencePublicFormalOutputRecord> {
    hala_bio_sequence_public_workspace_entry().formal_output_inventory
}

pub fn hala_bio_sequence_public_workspace_entry_formal_output_count() -> usize {
    hala_bio_sequence_public_workspace_entry_formal_output_inventory().len()
}

pub fn hala_bio_sequence_public_workspace_entry_formal_output_get(
    index: usize,
) -> Option<BioSequencePublicFormalOutputRecord> {
    hala_bio_sequence_public_workspace_entry_formal_output_inventory()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_public_workspace_entry_formal_output_find(
    public_sample_id: &str,
    object_kind: Option<&str>,
) -> Option<BioSequencePublicFormalOutputRecord> {
    if public_sample_id.is_empty() {
        return None;
    }

    hala_bio_sequence_public_workspace_entry_formal_output_inventory()
        .into_iter()
        .find(|record| {
            record.public_sample_id == public_sample_id
                && object_kind
                    .map(|expected| record.object_kind == expected)
                    .unwrap_or(true)
        })
}

pub fn hala_bio_sequence_public_workspace_entry_integration_targets() -> Vec<String> {
    hala_bio_sequence_public_workspace_entry().integration_targets
}

pub fn hala_bio_sequence_public_workspace_entry_integration_target_count() -> usize {
    hala_bio_sequence_public_workspace_entry_integration_targets().len()
}

pub fn hala_bio_sequence_public_workspace_entry_integration_target_get(
    index: usize,
) -> Option<String> {
    hala_bio_sequence_public_workspace_entry_integration_targets()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_public_workspace_entry_integration_target_find(
    target: &str,
) -> Option<String> {
    if target.is_empty() {
        return None;
    }

    hala_bio_sequence_public_workspace_entry_integration_targets()
        .into_iter()
        .find(|candidate| candidate == target)
}

fn hala_bio_sequence_public_formal_output_inventory_from_packet(
    packet: &BioSequenceFoundationPacket,
) -> Vec<BioSequencePublicFormalOutputRecord> {
    let archive_asset_path = hala_bio_sequence_asset_path("bio_sequence_formal_asset_archive")
        .unwrap_or_else(|| "assets/bio_sequence_formal_asset_archive.json".to_string());
    let mut inventory = Vec::new();
    let mut seen = BTreeSet::new();

    for sample in hala_bio_sequence_acceptance_samples_filtered(true) {
        if !sample.source_archive_record_id.is_empty() {
            if let Some(record) = packet
                .archive_records
                .iter()
                .find(|record| record.record_id == sample.source_archive_record_id)
            {
                let dedupe_key = (sample.sample_id.clone(), record.object_kind.clone());
                if seen.insert(dedupe_key) {
                    inventory.push(BioSequencePublicFormalOutputRecord {
                        public_sample_id: sample.sample_id.clone(),
                        display_name: sample.title.clone(),
                        object_kind: record.object_kind.clone(),
                        template_id: record.template_id.clone(),
                        workflow_ids: record.workflow_ids.clone(),
                        integration_targets: record.integration_targets.clone(),
                        archive_scope: record.archive_scope.clone(),
                        archive_asset_path: archive_asset_path.clone(),
                        workspace_path: hala_bio_sequence_public_formal_output_workspace_path(
                            &sample.sample_id,
                            &record.object_kind,
                        ),
                    });
                }
            }
        }

        for record in packet.archive_records.iter().filter(|record| {
            record
                .source_sample_ids
                .iter()
                .any(|id| id == &sample.sample_id)
        }) {
            let dedupe_key = (sample.sample_id.clone(), record.object_kind.clone());
            if !seen.insert(dedupe_key) {
                continue;
            }

            inventory.push(BioSequencePublicFormalOutputRecord {
                public_sample_id: sample.sample_id.clone(),
                display_name: record.display_name.clone(),
                object_kind: record.object_kind.clone(),
                template_id: record.template_id.clone(),
                workflow_ids: record.workflow_ids.clone(),
                integration_targets: record.integration_targets.clone(),
                archive_scope: record.archive_scope.clone(),
                archive_asset_path: archive_asset_path.clone(),
                workspace_path: hala_bio_sequence_public_formal_output_workspace_path(
                    &sample.sample_id,
                    &record.object_kind,
                ),
            });
        }
    }

    inventory
}

pub fn hala_bio_sequence_public_formal_output_inventory() -> Vec<BioSequencePublicFormalOutputRecord>
{
    hala_bio_sequence_public_formal_output_inventory_from_packet(
        &hala_bio_sequence_foundation_packet(),
    )
}

pub fn hala_bio_sequence_public_formal_output_count() -> usize {
    hala_bio_sequence_public_formal_output_inventory().len()
}

pub fn hala_bio_sequence_public_formal_output_get(
    index: usize,
) -> Option<BioSequencePublicFormalOutputRecord> {
    hala_bio_sequence_public_formal_output_inventory()
        .get(index)
        .cloned()
}

fn hala_bio_sequence_public_formal_output_sample_from_acceptance_sample(
    sample: BioSequenceAcceptanceSample,
) -> Option<BioSequencePublicFormalOutputSample> {
    if sample.expected_object_kind == "sequence_batch" {
        return None;
    }

    Some(BioSequencePublicFormalOutputSample {
        sample_id: sample.sample_id.clone(),
        title: sample.title.clone(),
        format_kind: sample.format.clone(),
        molecule: sample.molecule.clone(),
        workflow_role: sample.workflow_role.clone(),
        expected_object_kind: sample.expected_object_kind.clone(),
        expected_asset_kind: sample.expected_asset_kind.clone(),
        source_archive_record_id: sample.source_archive_record_id.clone(),
        expected_record_count: sample.expected_record_count,
        expected_total_bases: sample.expected_total_bases,
        expected_ambiguous_bases: sample.expected_ambiguous_bases,
        expected_bridge_required: sample.expected_bridge_required,
        template_id: sample.template_id.clone(),
        workspace_path: hala_bio_sequence_public_formal_output_workspace_path(
            &sample.sample_id,
            &sample.expected_object_kind,
        ),
        workflow_lanes: sample.workflow_lanes.clone(),
    })
}

pub fn hala_bio_sequence_public_formal_output_samples() -> Vec<BioSequencePublicFormalOutputSample>
{
    hala_bio_sequence_acceptance_samples_filtered(true)
        .into_iter()
        .filter_map(hala_bio_sequence_public_formal_output_sample_from_acceptance_sample)
        .collect()
}

pub fn hala_bio_sequence_public_formal_output_sample_count() -> usize {
    hala_bio_sequence_public_formal_output_samples().len()
}

pub fn hala_bio_sequence_public_formal_output_sample_get(
    index: usize,
) -> Option<BioSequencePublicFormalOutputSample> {
    hala_bio_sequence_public_formal_output_samples()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_public_formal_output_sample(
    sample_id: &str,
) -> Option<BioSequencePublicFormalOutputSample> {
    hala_bio_sequence_public_formal_output_samples()
        .into_iter()
        .find(|sample| sample.sample_id == sample_id)
}

pub fn hala_bio_sequence_public_formal_output_sample_ids() -> Vec<String> {
    hala_bio_sequence_public_formal_output_samples()
        .into_iter()
        .map(|sample| sample.sample_id)
        .collect()
}

pub fn hala_bio_sequence_public_formal_output_sample_id_count() -> usize {
    hala_bio_sequence_public_formal_output_sample_ids().len()
}

pub fn hala_bio_sequence_public_formal_output_sample_id_get(index: usize) -> Option<String> {
    hala_bio_sequence_public_formal_output_sample_ids()
        .get(index)
        .cloned()
}

pub fn hala_bio_sequence_public_formal_output_sample_id_find(sample_id: &str) -> Option<String> {
    if sample_id.is_empty() {
        return None;
    }

    hala_bio_sequence_public_formal_output_sample_ids()
        .into_iter()
        .find(|candidate| candidate == sample_id)
}

pub fn hala_bio_sequence_public_formal_output_find(
    public_sample_id: &str,
    object_kind: Option<&str>,
) -> Option<BioSequencePublicFormalOutputRecord> {
    hala_bio_sequence_public_formal_output_inventory()
        .into_iter()
        .find(|record| {
            record.public_sample_id == public_sample_id
                && object_kind
                    .map(|expected| record.object_kind == expected)
                    .unwrap_or(true)
        })
}

pub fn hala_bio_sequence_delivery_coverage() -> BioSequenceDeliveryCoverage {
    let mut coverage = BioSequenceDeliveryCoverage {
        functional: Vec::new(),
        performance: Vec::new(),
        diagnostic: Vec::new(),
        documentation: Vec::new(),
        template: Vec::new(),
        asset_archive: Vec::new(),
        public_sample: Vec::new(),
        public_capabilities: hala_bio_sequence_public_capabilities(),
        internal_validation_capabilities: hala_bio_sequence_internal_validation_capabilities(),
    };

    for deliverable in hala_bio_sequence_stage_deliverables() {
        let target = match deliverable.category.as_str() {
            "functional" => &mut coverage.functional,
            "performance" => &mut coverage.performance,
            "diagnostic" => &mut coverage.diagnostic,
            "documentation" => &mut coverage.documentation,
            "template" => &mut coverage.template,
            "asset_archive" => &mut coverage.asset_archive,
            "public_sample" => &mut coverage.public_sample,
            _ => continue,
        };
        target.push(deliverable.deliverable_id);
    }

    coverage
}

pub fn hala_bio_sequence_freeze_readiness_report() -> BioSequenceFreezeReadinessReport {
    let expected_public_capabilities = [
        "detect_input_route",
        "read_fasta_fastq",
        "write_fasta_fastq",
        "build_sample_metadata_directory",
        "reconcile_samples",
        "build_qc_report",
        "build_sequence_index_repository",
        "archive_formal_asset_records",
        "validate_formal_asset_archive",
        "serialize_formal_assets",
        "compare_formal_assets",
        "ingest_formal_workspace_assets",
    ];
    let expected_internal_validation_capabilities = [
        "read_sam_bam_cram_headers",
        "bridge_raw_vcf_bcf_into_variant_package",
        "bridge_raw_fai_gzi_into_index_repository",
        "anchor_extension_execution_chain",
        "batch_effect_correction_planning",
    ];
    let expected_formal_objects = [
        "sequence_batch",
        "sample_metadata_directory",
        "qc_report",
        "sequence_index_repository",
        "variant_result_package",
    ];
    let expected_workflows = [
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
    ];
    let expected_stage_deliverables = [
        "functional",
        "performance",
        "diagnostic",
        "documentation",
        "template",
        "asset_archive",
        "public_sample",
    ];
    let expected_public_sample_ids = [
        "genome_reference_fasta_public",
        "genome_reads_fastq_public",
        "transcriptome_reads_fastq_public",
        "protein_reference_fasta_public",
        "protein_metadata_directory_public",
        "transcriptome_qc_report_public",
        "sequence_index_repository_public",
        "variant_result_package_public",
    ];
    let expected_archive_object_kinds = [
        "sample_metadata_directory",
        "qc_report",
        "sequence_index_repository",
        "variant_result_package",
    ];
    let expected_integration_targets = [
        "desktop_workspace",
        "scheduler",
        "project_space",
        "visualization",
        "reporting",
        "database",
    ];
    let expected_workflow_asset_packs = [
        "workflow_pack.genome_variant_analysis.public_outputs",
        "workflow_pack.transcriptome_single_cell_analysis.public_outputs",
        "workflow_pack.genome_reference_analysis.public_outputs",
        "workflow_pack.proteome_reference_analysis.public_outputs",
    ];
    let expected_shared_foundation_alignment = [
        "\u{7EDF}\u{4E00}\u{8FD0}\u{884C}\u{65F6}\u{4E0E}\u{9519}\u{8BEF}\u{6A21}\u{578B}",
        "\u{7EDF}\u{4E00}\u{5185}\u{5B58}\u{5206}\u{914D}\u{4E0E}\u{5BF9}\u{8C61}\u{6C60}",
        "\u{6570}\u{7EC4}\u{5F20}\u{91CF}\u{4E0E}\u{7A00}\u{758F}\u{5BB9}\u{5668}",
        "\u{6570}\u{503C}\u{4E0E}\u{7279}\u{6B8A}\u{51FD}\u{6570}\u{6838}\u{5FC3}",
        "\u{4F18}\u{5316}\u{4E0E}\u{81EA}\u{52A8}\u{5FAE}\u{5206}",
        "\u{4EFB}\u{52A1}\u{8C03}\u{5EA6}\u{4E0E}\u{5DE5}\u{4F5C}\u{7A83}\u{53D6}",
        "SIMD \u{4E0E} CPU \u{5FAE}\u{5185}\u{6838}",
        "GPU \u{540E}\u{7AEF}\u{4E0E}\u{8BBE}\u{5907}\u{62BD}\u{8C61}",
    ];

    let packet_id =
        hala_bio_sequence_json_string_field(BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON, "packet")
            .unwrap_or("P25-BIO-SEQUENCE-FOUNDATION-001")
            .to_string();
    let stage =
        hala_bio_sequence_json_string_field(BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON, "stage")
            .unwrap_or("foundation_freeze")
            .to_string();
    let public_capabilities = hala_bio_sequence_public_capabilities();
    let internal_validation_capabilities = hala_bio_sequence_internal_validation_capabilities();
    let formal_objects = hala_bio_sequence_formal_objects();
    let workflows = hala_bio_sequence_workflow_contracts();
    let stage_deliverables = hala_bio_sequence_stage_deliverables();
    let acceptance_samples = hala_bio_sequence_acceptance_samples();
    let archive_records = hala_bio_sequence_archive_records();
    let workflow_asset_packs = hala_bio_sequence_workflow_asset_packs();
    let external_bridges = hala_bio_sequence_external_bridges();
    let promotion_rules = hala_bio_sequence_promotion_rules();
    let public_sample_ids = hala_bio_sequence_public_sample_ids();
    let integration_targets = hala_bio_sequence_integration_targets();
    let shared_foundation_alignment = hala_bio_sequence_shared_foundation_alignment();

    let public_capability_set: BTreeSet<&str> =
        public_capabilities.iter().map(String::as_str).collect();
    let internal_validation_set: BTreeSet<&str> = internal_validation_capabilities
        .iter()
        .map(String::as_str)
        .collect();
    let integration_target_set: BTreeSet<&str> =
        integration_targets.iter().map(String::as_str).collect();
    let shared_foundation_set: BTreeSet<&str> = shared_foundation_alignment
        .keys()
        .map(String::as_str)
        .collect();

    let public_capability_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_public_capabilities
            .iter()
            .filter(|item| public_capability_set.contains(**item))
            .count(),
        expected_public_capabilities.len(),
    );
    let internal_validation_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_internal_validation_capabilities
            .iter()
            .filter(|item| internal_validation_set.contains(**item))
            .count(),
        expected_internal_validation_capabilities.len(),
    );
    let formal_object_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_formal_objects
            .iter()
            .filter(|object_id| {
                formal_objects.iter().any(|item| {
                    item.object_id == **object_id
                        && !item.asset_path.is_empty()
                        && !item.required_by_workflows.is_empty()
                        && !item.integration_targets.is_empty()
                })
            })
            .count(),
        expected_formal_objects.len(),
    );
    let workflow_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_workflows
            .iter()
            .filter(|workflow_id| {
                workflows.iter().any(|item| {
                    item.workflow_id == **workflow_id
                        && !item.required_objects.is_empty()
                        && !item.outputs.is_empty()
                })
            })
            .count(),
        expected_workflows.len(),
    );

    let deliverable_categories: BTreeSet<&str> = stage_deliverables
        .iter()
        .map(|item| item.category.as_str())
        .collect();
    let stage_deliverable_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_stage_deliverables
            .iter()
            .filter(|category| deliverable_categories.contains(**category))
            .count(),
        expected_stage_deliverables.len(),
    );
    let acceptance_sample_coverage_ratio = hala_bio_sequence_coverage_ratio(
        acceptance_samples
            .iter()
            .filter(|sample| {
                !sample.template_id.is_empty()
                    && !sample.workflow_lanes.is_empty()
                    && !sample.gate_ids.is_empty()
            })
            .count(),
        acceptance_samples.len(),
    );
    let public_sample_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_public_sample_ids
            .iter()
            .filter(|sample_id| {
                acceptance_samples
                    .iter()
                    .any(|sample| sample.sample_id == **sample_id && sample.is_public)
            })
            .count(),
        expected_public_sample_ids.len(),
    );
    let archive_record_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_archive_object_kinds
            .iter()
            .filter(|object_kind| {
                archive_records.iter().any(|record| {
                    record.object_kind == **object_kind
                        && !record.required_diagnostic_tags.is_empty()
                })
            })
            .count(),
        expected_archive_object_kinds.len(),
    );
    let workflow_asset_pack_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_workflow_asset_packs
            .iter()
            .filter(|pack_id| {
                workflow_asset_packs.iter().any(|pack| {
                    pack.pack_id == **pack_id
                        && !pack.workflow_ids.is_empty()
                        && !pack.record_ids.is_empty()
                })
            })
            .count(),
        expected_workflow_asset_packs.len(),
    );
    let bridge_exit_coverage_ratio = hala_bio_sequence_coverage_ratio(
        external_bridges
            .iter()
            .filter(|bridge| {
                !bridge.scope.is_empty()
                    && !bridge.replacement_plan.is_empty()
                    && !bridge.exit_condition.is_empty()
            })
            .count(),
        external_bridges.len(),
    );
    let shared_foundation_alignment_ratio = hala_bio_sequence_coverage_ratio(
        expected_shared_foundation_alignment
            .iter()
            .filter(|item| shared_foundation_set.contains(**item))
            .count(),
        expected_shared_foundation_alignment.len(),
    );
    let integration_target_coverage_ratio = hala_bio_sequence_coverage_ratio(
        expected_integration_targets
            .iter()
            .filter(|item| integration_target_set.contains(**item))
            .count(),
        expected_integration_targets.len(),
    );

    let mut gate_statuses = BTreeMap::new();
    gate_statuses.insert(
        "public_capability_coverage".to_string(),
        public_capability_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "internal_validation_coverage".to_string(),
        internal_validation_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "formal_object_coverage".to_string(),
        formal_object_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "workflow_coverage".to_string(),
        workflow_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "stage_deliverable_coverage".to_string(),
        stage_deliverable_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "acceptance_sample_coverage".to_string(),
        acceptance_sample_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "public_sample_coverage".to_string(),
        public_sample_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "archive_record_coverage".to_string(),
        archive_record_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "workflow_asset_pack_coverage".to_string(),
        workflow_asset_pack_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "bridge_exit_coverage".to_string(),
        bridge_exit_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "shared_foundation_alignment".to_string(),
        shared_foundation_alignment_ratio >= 1.0,
    );
    gate_statuses.insert(
        "integration_target_coverage".to_string(),
        integration_target_coverage_ratio >= 1.0,
    );
    gate_statuses.insert(
        "promotion_rules_documented".to_string(),
        !promotion_rules.is_empty(),
    );
    gate_statuses.insert(
        "public_sample_manifest_declared".to_string(),
        public_sample_ids.len() == expected_public_sample_ids.len(),
    );

    let blocking_items = gate_statuses
        .iter()
        .filter(|(_, passed)| !**passed)
        .map(|(gate_id, _)| gate_id.clone())
        .collect::<Vec<_>>();
    let promotion_ready = blocking_items.is_empty();

    BioSequenceFreezeReadinessReport {
        packet_id,
        stage,
        status: if promotion_ready {
            "ready".to_string()
        } else {
            "blocked".to_string()
        },
        public_capability_count: public_capabilities.len(),
        internal_validation_capability_count: internal_validation_capabilities.len(),
        formal_object_count: formal_objects.len(),
        workflow_count: workflows.len(),
        stage_deliverable_count: stage_deliverables.len(),
        acceptance_sample_count: acceptance_samples.len(),
        public_sample_count: public_sample_ids.len(),
        archive_record_count: archive_records.len(),
        workflow_asset_pack_count: workflow_asset_packs.len(),
        external_bridge_count: external_bridges.len(),
        promotion_rule_count: promotion_rules.len(),
        shared_foundation_alignment_count: shared_foundation_alignment.len(),
        integration_target_count: integration_targets.len(),
        public_capability_coverage_ratio,
        internal_validation_coverage_ratio,
        formal_object_coverage_ratio,
        workflow_coverage_ratio,
        stage_deliverable_coverage_ratio,
        acceptance_sample_coverage_ratio,
        public_sample_coverage_ratio,
        archive_record_coverage_ratio,
        workflow_asset_pack_coverage_ratio,
        bridge_exit_coverage_ratio,
        shared_foundation_alignment_ratio,
        integration_target_coverage_ratio,
        gate_statuses,
        blocking_items,
        promotion_ready,
    }
}

pub fn hala_bio_sequence_public_delivery_coverage() -> BioSequenceDeliveryCoverage {
    hala_bio_sequence_delivery_coverage()
}

pub fn hala_bio_sequence_public_freeze_readiness_report() -> BioSequenceFreezeReadinessReport {
    hala_bio_sequence_freeze_readiness_report()
}

pub fn hala_bio_sequence_foundation_packet() -> BioSequenceFoundationPacket {
    let packet_id =
        hala_bio_sequence_json_string_field(BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON, "packet")
            .unwrap_or("P25-BIO-SEQUENCE-FOUNDATION-001")
            .to_string();
    let stage =
        hala_bio_sequence_json_string_field(BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON, "stage")
            .unwrap_or("foundation_freeze")
            .to_string();
    let version_semantics = hala_bio_sequence_json_string_field(
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        "version_semantics",
    )
    .unwrap_or("bio.sequence.foundation.v1")
    .to_string();
    let delivery_coverage = hala_bio_sequence_delivery_coverage();
    let freeze_readiness_report = hala_bio_sequence_freeze_readiness_report();
    let workspace_entry = hala_bio_sequence_workspace_entry();

    BioSequenceFoundationPacket {
        packet_id,
        stage,
        version_semantics,
        frozen_objects: hala_bio_sequence_json_string_array_field(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "frozen_objects",
        )
        .unwrap_or_default(),
        public_capabilities: hala_bio_sequence_public_capabilities(),
        internal_validation_capabilities: hala_bio_sequence_internal_validation_capabilities(),
        formal_objects: hala_bio_sequence_formal_objects(),
        formal_asset_packs: hala_bio_sequence_formal_asset_packs(),
        workflow_contracts: hala_bio_sequence_workflow_contracts(),
        acceptance_gates: hala_bio_sequence_acceptance_gates(),
        acceptance_samples: hala_bio_sequence_foundation_packet_acceptance_samples(),
        template_assets: hala_bio_sequence_template_assets(),
        archive_records: hala_bio_sequence_archive_records(),
        workflow_asset_packs: hala_bio_sequence_workflow_asset_packs(),
        external_bridges: hala_bio_sequence_external_bridges(),
        promotion_rules: hala_bio_sequence_promotion_rules(),
        stage_deliverables: hala_bio_sequence_stage_deliverables(),
        asset_manifest: hala_bio_sequence_asset_manifest(),
        asset_paths: hala_bio_sequence_json_string_array_field(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "asset_paths",
        )
        .unwrap_or_default(),
        integration_targets: hala_bio_sequence_integration_targets(),
        shared_foundation_alignment: hala_bio_sequence_shared_foundation_alignment(),
        reference_alignment: hala_bio_sequence_reference_alignment(),
        handoff_contracts: hala_bio_sequence_handoff_contracts(),
        hardware_evaluation_lanes: hala_bio_sequence_json_string_array_field(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "hardware_evaluation_lanes",
        )
        .unwrap_or_default(),
        degradation_paths: hala_bio_sequence_degradation_paths(),
        stage_exit_criteria: hala_bio_sequence_json_string_array_field(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage_exit_criteria",
        )
        .unwrap_or_default(),
        delivery_coverage,
        freeze_readiness_report,
        workspace_entry,
    }
}

fn hala_bio_sequence_asset_manifest_entries_json(
    entries: &[BioSequenceAssetManifestEntry],
) -> String {
    let mut json = String::from("[");

    for (index, entry) in entries.iter().enumerate() {
        if index > 0 {
            json.push(',');
        }
        let _ = write!(
            &mut json,
            concat!(
                "\n  {{",
                "\"asset_name\":\"{}\",",
                "\"path\":\"{}\",",
                "\"version\":\"{}\",",
                "\"sha256\":\"{}\"",
                "}}"
            ),
            hala_bio_sequence_json_escape(entry.asset_name),
            hala_bio_sequence_json_escape(&entry.path),
            hala_bio_sequence_json_escape(entry.version),
            hala_bio_sequence_json_escape(&entry.sha256)
        );
    }

    if !entries.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_bio_sequence_public_formal_output_inventory_json(
    packet: &BioSequenceFoundationPacket,
) -> String {
    let inventory = hala_bio_sequence_public_formal_output_inventory_from_packet(packet);
    let mut entries = Vec::new();

    for item in inventory {
        entries.push(format!(
            concat!(
                "    {{\n",
                "      \"public_sample_id\": \"{}\",\n",
                "      \"display_name\": \"{}\",\n",
                "      \"object_kind\": \"{}\",\n",
                "      \"template_id\": \"{}\",\n",
                "      \"workflow_ids\": {},\n",
                "      \"integration_targets\": {},\n",
                "      \"archive_scope\": {},\n",
                "      \"archive_asset_path\": \"{}\",\n",
                "      \"workspace_path\": \"{}\"\n",
                "    }}"
            ),
            hala_bio_sequence_json_escape(&item.public_sample_id),
            hala_bio_sequence_json_escape(&item.display_name),
            hala_bio_sequence_json_escape(&item.object_kind),
            hala_bio_sequence_json_escape(&item.template_id),
            hala_bio_sequence_json_string_values(item.workflow_ids.iter().map(String::as_str)),
            hala_bio_sequence_json_string_values(
                item.integration_targets.iter().map(String::as_str)
            ),
            hala_bio_sequence_json_string_values(item.archive_scope.iter().map(String::as_str)),
            hala_bio_sequence_json_escape(&item.archive_asset_path),
            hala_bio_sequence_json_escape(&item.workspace_path)
        ));
    }

    if entries.is_empty() {
        "[]".to_string()
    } else {
        format!("[\n{}\n  ]", entries.join(",\n"))
    }
}

fn hala_bio_sequence_public_workspace_entry_json_impl(
    packet: &BioSequenceFoundationPacket,
) -> String {
    let entry = hala_bio_sequence_public_workspace_entry_from_packet(packet);

    format!(
        concat!(
            "{{\n",
            "  \"entry_id\": \"{}\",\n",
            "  \"packet_id\": \"{}\",\n",
            "  \"public_sample_ids\": {},\n",
            "  \"acceptance_sample_ids\": {},\n",
            "  \"formal_output_inventory\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"asset_path\": \"{}\"\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&entry.entry_id),
        hala_bio_sequence_json_escape(&entry.packet_id),
        hala_bio_sequence_json_string_values(entry.public_sample_ids.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            entry.acceptance_sample_ids.iter().map(String::as_str)
        ),
        hala_bio_sequence_public_formal_output_inventory_json(packet),
        hala_bio_sequence_json_string_values(entry.integration_targets.iter().map(String::as_str)),
        hala_bio_sequence_json_escape(&entry.asset_path)
    )
}

pub fn hala_bio_sequence_public_workspace_entry_json() -> String {
    let packet = hala_bio_sequence_foundation_packet();
    hala_bio_sequence_public_workspace_entry_json_impl(&packet)
}

pub fn hala_bio_sequence_workspace_entry_json(entry: &BioSequenceWorkspaceEntry) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"entry_id\": \"{}\",\n",
            "  \"packet_id\": \"{}\",\n",
            "  \"public_sample_ids\": {},\n",
            "  \"acceptance_sample_ids\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"asset_path\": \"{}\"\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&entry.entry_id),
        hala_bio_sequence_json_escape(&entry.packet_id),
        hala_bio_sequence_json_string_values(entry.public_sample_ids.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            entry.acceptance_sample_ids.iter().map(String::as_str)
        ),
        hala_bio_sequence_json_string_values(entry.integration_targets.iter().map(String::as_str)),
        hala_bio_sequence_json_escape(&entry.asset_path)
    )
}

pub fn hala_bio_sequence_acceptance_evaluation_json(
    evaluation: &BioSequenceAcceptanceEvaluation,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"metrics\": {},\n",
            "  \"sample_reports\": {},\n",
            "  \"passed\": {},\n",
            "  \"failing_gate_ids\": {},\n",
            "  \"diagnostics\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_f64_map_owned(&evaluation.metrics),
        hala_bio_sequence_acceptance_sample_reports_json(&evaluation.sample_reports),
        hala_bio_sequence_json_bool(evaluation.passed),
        hala_bio_sequence_json_string_values(
            evaluation.failing_gate_ids.iter().map(String::as_str)
        ),
        hala_bio_sequence_diagnostics_json(&evaluation.diagnostics),
    )
}

fn hala_bio_sequence_public_acceptance_evaluation_json_impl(
    evaluation: &BioSequenceAcceptanceEvaluation,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"metrics\": {},\n",
            "  \"sample_reports\": {},\n",
            "  \"passed\": {},\n",
            "  \"failing_gate_ids\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_f64_map_owned(&evaluation.metrics),
        hala_bio_sequence_public_acceptance_sample_reports_json(&evaluation.sample_reports),
        hala_bio_sequence_json_bool(evaluation.passed),
        hala_bio_sequence_json_string_values(
            evaluation.failing_gate_ids.iter().map(String::as_str)
        ),
    )
}

pub fn hala_bio_sequence_public_acceptance_evaluation_json() -> String {
    let evaluation = hala_bio_sequence_public_acceptance_evaluation();
    hala_bio_sequence_public_acceptance_evaluation_json_impl(&evaluation)
}

pub fn hala_bio_sequence_delivery_coverage_json(coverage: &BioSequenceDeliveryCoverage) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"functional\": {},\n",
            "  \"performance\": {},\n",
            "  \"diagnostic\": {},\n",
            "  \"documentation\": {},\n",
            "  \"template\": {},\n",
            "  \"asset_archive\": {},\n",
            "  \"public_sample\": {},\n",
            "  \"public_capabilities\": {},\n",
            "  \"internal_validation_capabilities\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_string_values(coverage.functional.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(coverage.performance.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(coverage.diagnostic.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(coverage.documentation.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(coverage.template.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(coverage.asset_archive.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(coverage.public_sample.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            coverage.public_capabilities.iter().map(String::as_str)
        ),
        hala_bio_sequence_json_string_values(
            coverage
                .internal_validation_capabilities
                .iter()
                .map(String::as_str)
        )
    )
}

pub fn hala_bio_sequence_freeze_readiness_report_json(
    report: &BioSequenceFreezeReadinessReport,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"packet_id\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"status\": \"{}\",\n",
            "  \"public_capability_count\": {},\n",
            "  \"internal_validation_capability_count\": {},\n",
            "  \"formal_object_count\": {},\n",
            "  \"workflow_count\": {},\n",
            "  \"stage_deliverable_count\": {},\n",
            "  \"acceptance_sample_count\": {},\n",
            "  \"public_sample_count\": {},\n",
            "  \"archive_record_count\": {},\n",
            "  \"workflow_asset_pack_count\": {},\n",
            "  \"external_bridge_count\": {},\n",
            "  \"promotion_rule_count\": {},\n",
            "  \"shared_foundation_alignment_count\": {},\n",
            "  \"integration_target_count\": {},\n",
            "  \"public_capability_coverage_ratio\": {},\n",
            "  \"internal_validation_coverage_ratio\": {},\n",
            "  \"formal_object_coverage_ratio\": {},\n",
            "  \"workflow_coverage_ratio\": {},\n",
            "  \"stage_deliverable_coverage_ratio\": {},\n",
            "  \"acceptance_sample_coverage_ratio\": {},\n",
            "  \"public_sample_coverage_ratio\": {},\n",
            "  \"archive_record_coverage_ratio\": {},\n",
            "  \"workflow_asset_pack_coverage_ratio\": {},\n",
            "  \"bridge_exit_coverage_ratio\": {},\n",
            "  \"shared_foundation_alignment_ratio\": {},\n",
            "  \"integration_target_coverage_ratio\": {},\n",
            "  \"gate_statuses\": {},\n",
            "  \"blocking_items\": {},\n",
            "  \"promotion_ready\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&report.packet_id),
        hala_bio_sequence_json_escape(&report.stage),
        hala_bio_sequence_json_escape(&report.status),
        report.public_capability_count,
        report.internal_validation_capability_count,
        report.formal_object_count,
        report.workflow_count,
        report.stage_deliverable_count,
        report.acceptance_sample_count,
        report.public_sample_count,
        report.archive_record_count,
        report.workflow_asset_pack_count,
        report.external_bridge_count,
        report.promotion_rule_count,
        report.shared_foundation_alignment_count,
        report.integration_target_count,
        report.public_capability_coverage_ratio,
        report.internal_validation_coverage_ratio,
        report.formal_object_coverage_ratio,
        report.workflow_coverage_ratio,
        report.stage_deliverable_coverage_ratio,
        report.acceptance_sample_coverage_ratio,
        report.public_sample_coverage_ratio,
        report.archive_record_coverage_ratio,
        report.workflow_asset_pack_coverage_ratio,
        report.bridge_exit_coverage_ratio,
        report.shared_foundation_alignment_ratio,
        report.integration_target_coverage_ratio,
        hala_bio_sequence_json_bool_map_owned(&report.gate_statuses),
        hala_bio_sequence_json_string_values(report.blocking_items.iter().map(String::as_str)),
        hala_bio_sequence_json_bool(report.promotion_ready)
    )
}

fn hala_bio_sequence_foundation_packet_json_impl(packet: &BioSequenceFoundationPacket) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"packet_id\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"version_semantics\": \"{}\",\n",
            "  \"foundation_manifest\": {},\n",
            "  \"acceptance_gates\": {},\n",
            "  \"acceptance_samples\": {},\n",
            "  \"workspace_templates\": {},\n",
            "  \"formal_asset_archive\": {},\n",
            "  \"asset_manifest\": {},\n",
            "  \"formal_objects\": {},\n",
            "  \"formal_asset_packs\": {},\n",
            "  \"workflow_contracts\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"archive_records\": {},\n",
            "  \"workflow_asset_packs\": {},\n",
            "  \"external_bridges\": {},\n",
            "  \"promotion_rules\": {},\n",
            "  \"stage_deliverables\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"shared_foundation_alignment\": {},\n",
            "  \"reference_alignment\": {},\n",
            "  \"handoff_contracts\": {},\n",
            "  \"degradation_paths\": {},\n",
            "  \"delivery_coverage\": {},\n",
            "  \"freeze_readiness_report\": {},\n",
            "  \"workspace_entry\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&packet.packet_id),
        hala_bio_sequence_json_escape(&packet.stage),
        hala_bio_sequence_json_escape(&packet.version_semantics),
        BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
        BIO_SEQUENCE_ACCEPTANCE_GATES_JSON,
        BIO_SEQUENCE_ACCEPTANCE_SAMPLES_JSON,
        BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON,
        BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON,
        hala_bio_sequence_asset_manifest_entries_json(&packet.asset_manifest),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_objects",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_asset_packs",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "workflows_served",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON,
            "template_assets"
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON,
            "archive_records"
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON,
            "workflow_asset_packs",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "external_bridges",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "promotion_rules",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage_deliverables",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "integration_targets",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_json_string_map_owned(&packet.shared_foundation_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.reference_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.handoff_contracts),
        hala_bio_sequence_json_string_map_owned(&packet.degradation_paths),
        hala_bio_sequence_delivery_coverage_json(&packet.delivery_coverage),
        hala_bio_sequence_freeze_readiness_report_json(&packet.freeze_readiness_report),
        hala_bio_sequence_workspace_entry_json(&packet.workspace_entry)
    )
}

pub fn hala_bio_sequence_foundation_packet_json() -> String {
    let packet = hala_bio_sequence_foundation_packet();
    hala_bio_sequence_foundation_packet_json_impl(&packet)
}

fn hala_bio_sequence_public_foundation_packet_json_impl(
    packet: &BioSequenceFoundationPacket,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"packet_id\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"version_semantics\": \"{}\",\n",
            "  \"acceptance_gates\": {},\n",
            "  \"acceptance_samples\": {},\n",
            "  \"workspace_templates\": {},\n",
            "  \"asset_manifest\": {},\n",
            "  \"formal_objects\": {},\n",
            "  \"workflow_contracts\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"external_bridges\": {},\n",
            "  \"promotion_rules\": {},\n",
            "  \"stage_deliverables\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"shared_foundation_alignment\": {},\n",
            "  \"reference_alignment\": {},\n",
            "  \"handoff_contracts\": {},\n",
            "  \"degradation_paths\": {},\n",
            "  \"delivery_coverage\": {},\n",
            "  \"freeze_readiness_report\": {},\n",
            "  \"workspace_entry\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&packet.packet_id),
        hala_bio_sequence_json_escape(&packet.stage),
        hala_bio_sequence_json_escape(&packet.version_semantics),
        BIO_SEQUENCE_ACCEPTANCE_GATES_JSON,
        hala_bio_sequence_acceptance_samples_json(&packet.acceptance_samples),
        BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON,
        hala_bio_sequence_asset_manifest_entries_json(&packet.asset_manifest),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_objects",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "workflows_served",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON,
            "template_assets"
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "external_bridges",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "promotion_rules",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage_deliverables",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_json_string_values(packet.integration_targets.iter().map(String::as_str)),
        hala_bio_sequence_json_string_map_owned(&packet.shared_foundation_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.reference_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.handoff_contracts),
        hala_bio_sequence_json_string_map_owned(&packet.degradation_paths),
        hala_bio_sequence_delivery_coverage_json(&packet.delivery_coverage),
        hala_bio_sequence_freeze_readiness_report_json(&packet.freeze_readiness_report),
        hala_bio_sequence_public_workspace_entry_json_impl(packet)
    )
}

pub fn hala_bio_sequence_public_foundation_packet_json() -> String {
    let packet = hala_bio_sequence_foundation_packet();
    hala_bio_sequence_public_foundation_packet_json_impl(&packet)
}

fn hala_bio_sequence_foundation_manifest_json_impl(
    packet: &BioSequenceFoundationPacket,
    acceptance_evaluation: &BioSequenceAcceptanceEvaluation,
    workspace_entry_json: &str,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"packet_id\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"version_semantics\": \"{}\",\n",
            "  \"foundation_packet\": {},\n",
            "  \"acceptance_evaluation\": {},\n",
            "  \"workspace_entry\": {},\n",
            "  \"public_capabilities\": {},\n",
            "  \"internal_validation_capabilities\": {},\n",
            "  \"formal_objects\": {},\n",
            "  \"formal_asset_packs\": {},\n",
            "  \"workflow_contracts\": {},\n",
            "  \"acceptance_gates\": {},\n",
            "  \"acceptance_samples\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"archive_records\": {},\n",
            "  \"workflow_asset_packs\": {},\n",
            "  \"external_bridges\": {},\n",
            "  \"promotion_rules\": {},\n",
            "  \"stage_deliverables\": {},\n",
            "  \"asset_manifest\": {},\n",
            "  \"asset_paths\": {},\n",
            "  \"public_sample_ids\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"shared_foundation_alignment\": {},\n",
            "  \"reference_alignment\": {},\n",
            "  \"handoff_contracts\": {},\n",
            "  \"hardware_evaluation_lanes\": {},\n",
            "  \"degradation_paths\": {},\n",
            "  \"stage_exit_criteria\": {},\n",
            "  \"delivery_coverage\": {},\n",
            "  \"freeze_readiness_report\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&packet.packet_id),
        hala_bio_sequence_json_escape(&packet.stage),
        hala_bio_sequence_json_escape(&packet.version_semantics),
        hala_bio_sequence_foundation_packet_json_impl(&packet),
        hala_bio_sequence_acceptance_evaluation_json(&acceptance_evaluation),
        workspace_entry_json,
        hala_bio_sequence_json_string_values(packet.public_capabilities.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            packet
                .internal_validation_capabilities
                .iter()
                .map(String::as_str)
        ),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_objects",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_asset_packs",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "workflows_served",
        )
        .unwrap_or("[]"),
        BIO_SEQUENCE_ACCEPTANCE_GATES_JSON,
        BIO_SEQUENCE_ACCEPTANCE_SAMPLES_JSON,
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON,
            "template_assets"
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON,
            "archive_records"
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE_JSON,
            "workflow_asset_packs",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "external_bridges",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "promotion_rules",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage_deliverables",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_asset_manifest_entries_json(&packet.asset_manifest),
        hala_bio_sequence_json_string_values(packet.asset_paths.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            packet
                .workspace_entry
                .public_sample_ids
                .iter()
                .map(String::as_str)
        ),
        hala_bio_sequence_json_string_values(packet.integration_targets.iter().map(String::as_str)),
        hala_bio_sequence_json_string_map_owned(&packet.shared_foundation_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.reference_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.handoff_contracts),
        hala_bio_sequence_json_string_values(
            packet.hardware_evaluation_lanes.iter().map(String::as_str)
        ),
        hala_bio_sequence_json_string_map_owned(&packet.degradation_paths),
        hala_bio_sequence_json_string_values(packet.stage_exit_criteria.iter().map(String::as_str)),
        hala_bio_sequence_delivery_coverage_json(&packet.delivery_coverage),
        hala_bio_sequence_freeze_readiness_report_json(&packet.freeze_readiness_report)
    )
}

pub fn hala_bio_sequence_foundation_manifest_json() -> String {
    let packet = hala_bio_sequence_foundation_packet();
    let acceptance_evaluation = hala_bio_sequence_acceptance_evaluation();
    let workspace_entry_json = hala_bio_sequence_workspace_entry_json(&packet.workspace_entry);
    hala_bio_sequence_foundation_manifest_json_impl(
        &packet,
        &acceptance_evaluation,
        &workspace_entry_json,
    )
}

fn hala_bio_sequence_public_foundation_manifest_json_impl(
    packet: &BioSequenceFoundationPacket,
) -> String {
    let acceptance_evaluation = hala_bio_sequence_public_acceptance_evaluation();
    let workspace_entry_json = hala_bio_sequence_public_workspace_entry_json_impl(packet);
    format!(
        concat!(
            "{{\n",
            "  \"packet_id\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"version_semantics\": \"{}\",\n",
            "  \"foundation_packet\": {},\n",
            "  \"acceptance_evaluation\": {},\n",
            "  \"workspace_entry\": {},\n",
            "  \"public_capabilities\": {},\n",
            "  \"internal_validation_capabilities\": {},\n",
            "  \"formal_objects\": {},\n",
            "  \"workflow_contracts\": {},\n",
            "  \"acceptance_gates\": {},\n",
            "  \"acceptance_samples\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"external_bridges\": {},\n",
            "  \"promotion_rules\": {},\n",
            "  \"stage_deliverables\": {},\n",
            "  \"asset_manifest\": {},\n",
            "  \"asset_paths\": {},\n",
            "  \"public_sample_ids\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"shared_foundation_alignment\": {},\n",
            "  \"reference_alignment\": {},\n",
            "  \"handoff_contracts\": {},\n",
            "  \"hardware_evaluation_lanes\": {},\n",
            "  \"degradation_paths\": {},\n",
            "  \"stage_exit_criteria\": {},\n",
            "  \"delivery_coverage\": {},\n",
            "  \"freeze_readiness_report\": {}\n",
            "}}"
        ),
        hala_bio_sequence_json_escape(&packet.packet_id),
        hala_bio_sequence_json_escape(&packet.stage),
        hala_bio_sequence_json_escape(&packet.version_semantics),
        hala_bio_sequence_public_foundation_packet_json_impl(packet),
        hala_bio_sequence_public_acceptance_evaluation_json_impl(&acceptance_evaluation),
        workspace_entry_json,
        hala_bio_sequence_json_string_values(packet.public_capabilities.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            packet
                .internal_validation_capabilities
                .iter()
                .map(String::as_str)
        ),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_objects",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "workflows_served",
        )
        .unwrap_or("[]"),
        BIO_SEQUENCE_ACCEPTANCE_GATES_JSON,
        hala_bio_sequence_acceptance_samples_json(&packet.acceptance_samples),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_WORKSPACE_TEMPLATES_JSON,
            "template_assets"
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "external_bridges",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "promotion_rules",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_extract_named_array(
            BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage_deliverables",
        )
        .unwrap_or("[]"),
        hala_bio_sequence_asset_manifest_entries_json(&packet.asset_manifest),
        hala_bio_sequence_json_string_values(packet.asset_paths.iter().map(String::as_str)),
        hala_bio_sequence_json_string_values(
            packet
                .workspace_entry
                .public_sample_ids
                .iter()
                .map(String::as_str)
        ),
        hala_bio_sequence_json_string_values(packet.integration_targets.iter().map(String::as_str)),
        hala_bio_sequence_json_string_map_owned(&packet.shared_foundation_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.reference_alignment),
        hala_bio_sequence_json_string_map_owned(&packet.handoff_contracts),
        hala_bio_sequence_json_string_values(
            packet.hardware_evaluation_lanes.iter().map(String::as_str)
        ),
        hala_bio_sequence_json_string_map_owned(&packet.degradation_paths),
        hala_bio_sequence_json_string_values(packet.stage_exit_criteria.iter().map(String::as_str)),
        hala_bio_sequence_delivery_coverage_json(&packet.delivery_coverage),
        hala_bio_sequence_freeze_readiness_report_json(&packet.freeze_readiness_report)
    )
}

pub fn hala_bio_sequence_public_foundation_manifest_json() -> String {
    let packet = hala_bio_sequence_foundation_packet();
    hala_bio_sequence_public_foundation_manifest_json_impl(&packet)
}

pub fn hala_bio_sequence_compare_assets(
    left: &BTreeMap<&str, &str>,
    right: &BTreeMap<&str, &str>,
) -> BioSequenceAssetComparison {
    let mut added = Vec::new();
    let mut removed = Vec::new();
    let mut changed = Vec::new();

    for name in left.keys() {
        if !right.contains_key(name) {
            removed.push((*name).to_string());
        }
    }
    for name in right.keys() {
        if !left.contains_key(name) {
            added.push((*name).to_string());
        }
    }
    for name in left.keys() {
        if let (Some(left_blob), Some(right_blob)) = (left.get(name), right.get(name)) {
            if left_blob != right_blob {
                changed.push(BioSequenceAssetDiffEntry {
                    asset_name: (*name).to_string(),
                    left_digest: hala_bio_sequence_sha256_hex(left_blob),
                    right_digest: hala_bio_sequence_sha256_hex(right_blob),
                });
            }
        }
    }

    BioSequenceAssetComparison {
        added,
        removed,
        changed,
    }
}

pub fn hala_bio_sequence_archive_assets(
    root: impl AsRef<Path>,
) -> io::Result<BTreeMap<String, String>> {
    let root_path = root.as_ref();
    fs::create_dir_all(root_path)?;

    let mut written = BTreeMap::new();
    for name in hala_bio_sequence_asset_names() {
        let file_name = match hala_bio_sequence_asset_file(name) {
            Some(value) => value,
            None => continue,
        };
        let text = match hala_bio_sequence_asset(name) {
            Some(value) => value,
            None => continue,
        };
        let target = root_path.join(file_name);
        fs::write(&target, text)?;
        written.insert((*name).to_string(), target.display().to_string());
    }

    let asset_manifest_path = root_path.join("asset_manifest.json");
    fs::write(
        &asset_manifest_path,
        hala_bio_sequence_asset_manifest_json(),
    )?;
    written.insert(
        "asset_manifest".to_string(),
        asset_manifest_path.display().to_string(),
    );
    Ok(written)
}

pub fn hala_bio_sequence_archive_workspace(
    root: impl AsRef<Path>,
) -> io::Result<BTreeMap<String, String>> {
    hala_bio_sequence_archive_workspace_filtered(root, false)
}

pub fn hala_bio_sequence_archive_workspace_filtered(
    root: impl AsRef<Path>,
    public_only: bool,
) -> io::Result<BTreeMap<String, String>> {
    let root_path = root.as_ref();
    let mut written = hala_bio_sequence_archive_assets(root_path)?;
    let foundation_packet = hala_bio_sequence_foundation_packet();
    let acceptance_evaluation = hala_bio_sequence_acceptance_evaluation_filtered(public_only);
    let workspace_entry_json = if public_only {
        hala_bio_sequence_public_workspace_entry_json_impl(&foundation_packet)
    } else {
        hala_bio_sequence_workspace_entry_json(&foundation_packet.workspace_entry)
    };
    let foundation_packet_json = if public_only {
        hala_bio_sequence_public_foundation_packet_json_impl(&foundation_packet)
    } else {
        hala_bio_sequence_foundation_packet_json_impl(&foundation_packet)
    };
    let foundation_manifest_json = if public_only {
        hala_bio_sequence_public_foundation_manifest_json_impl(&foundation_packet)
    } else {
        hala_bio_sequence_foundation_manifest_json()
    };
    let acceptance_evaluation_json = if public_only {
        hala_bio_sequence_public_acceptance_evaluation_json_impl(&acceptance_evaluation)
    } else {
        hala_bio_sequence_acceptance_evaluation_json(&acceptance_evaluation)
    };
    let outputs = [
        (
            "foundation_manifest.json",
            foundation_manifest_json,
            "foundation_manifest",
        ),
        (
            "acceptance_evaluation.json",
            acceptance_evaluation_json,
            "acceptance_evaluation",
        ),
        (
            "delivery_coverage.json",
            hala_bio_sequence_delivery_coverage_json(&foundation_packet.delivery_coverage),
            "delivery_coverage",
        ),
        (
            "freeze_readiness_report.json",
            hala_bio_sequence_freeze_readiness_report_json(
                &foundation_packet.freeze_readiness_report,
            ),
            "freeze_readiness_report",
        ),
        (
            "workspace_entry.json",
            workspace_entry_json,
            "workspace_entry",
        ),
        (
            "foundation_packet.json",
            foundation_packet_json,
            "foundation_packet",
        ),
    ];

    for (file_name, payload, key) in outputs {
        let path = root_path.join(file_name);
        fs::write(&path, payload)?;
        written.insert(key.to_string(), path.display().to_string());
    }

    Ok(written)
}

pub fn hala_bio_sequence_archive_public_workspace(
    root: impl AsRef<Path>,
) -> io::Result<BTreeMap<String, String>> {
    hala_bio_sequence_archive_workspace_filtered(root, true)
}

pub fn hala_bio_sequence_archive_foundation(
    root: impl AsRef<Path>,
) -> io::Result<BTreeMap<String, String>> {
    let root_path = root.as_ref();
    let mut written = hala_bio_sequence_archive_assets(root_path)?;
    let foundation_packet = hala_bio_sequence_foundation_packet();
    let acceptance_evaluation = hala_bio_sequence_acceptance_evaluation();
    let outputs = [
        (
            "bio_sequence_foundation_manifest.json",
            hala_bio_sequence_foundation_manifest_json(),
            "foundation_manifest",
        ),
        (
            "bio_sequence_acceptance_evaluation.json",
            hala_bio_sequence_acceptance_evaluation_json(&acceptance_evaluation),
            "acceptance_evaluation",
        ),
        (
            "bio_sequence_delivery_coverage.json",
            hala_bio_sequence_delivery_coverage_json(&foundation_packet.delivery_coverage),
            "delivery_coverage",
        ),
        (
            "bio_sequence_freeze_readiness_report.json",
            hala_bio_sequence_freeze_readiness_report_json(
                &foundation_packet.freeze_readiness_report,
            ),
            "freeze_readiness_report",
        ),
        (
            "bio_sequence_foundation_workspace_entry.json",
            hala_bio_sequence_workspace_entry_json(&foundation_packet.workspace_entry),
            "workspace_entry",
        ),
        (
            "bio_sequence_foundation_packet.json",
            hala_bio_sequence_foundation_packet_json_impl(&foundation_packet),
            "foundation_packet",
        ),
    ];

    for (file_name, payload, key) in outputs {
        let path = root_path.join(file_name);
        fs::write(&path, payload)?;
        written.insert(key.to_string(), path.display().to_string());
    }

    Ok(written)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeSet;
    use std::env;
    use std::path::PathBuf;
    use std::process;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn hala_bio_sequence_json_object_keys(text: &str) -> BTreeSet<String> {
        let bytes = text.as_bytes();
        let mut keys = BTreeSet::new();
        let mut index = 1usize;

        if bytes.first().copied() != Some(b'{') {
            return keys;
        }

        while index + 1 < bytes.len() {
            index = hala_bio_sequence_skip_ws(bytes, index);
            if index + 1 >= bytes.len() || bytes[index] == b'}' {
                break;
            }
            if bytes[index] == b',' {
                index += 1;
                continue;
            }
            let Some((key, next_index)) = hala_bio_sequence_parse_json_string(bytes, index) else {
                break;
            };
            keys.insert(key);
            index = hala_bio_sequence_skip_ws(bytes, next_index);
            if index >= bytes.len() || bytes[index] != b':' {
                break;
            }
            index = hala_bio_sequence_skip_ws(bytes, index + 1);
            if index >= bytes.len() {
                break;
            }

            let next_value_index = match bytes[index] {
                b'{' => hala_bio_sequence_extract_balanced_range(text, index, b'{', b'}')
                    .map(|(_, end)| end),
                b'[' => hala_bio_sequence_extract_balanced_range(text, index, b'[', b']')
                    .map(|(_, end)| end),
                b'"' => hala_bio_sequence_parse_json_string(bytes, index).map(|(_, end)| end),
                _ => {
                    let mut end = index;
                    while end < bytes.len() && bytes[end] != b',' && bytes[end] != b'}' {
                        end += 1;
                    }
                    Some(end)
                }
            };

            let Some(next_value_index) = next_value_index else {
                break;
            };
            index = next_value_index;
        }

        keys
    }

    #[test]
    fn foundation_packet_surface_matches_manifest_contract() {
        let packet = hala_bio_sequence_foundation_packet();

        assert_eq!(packet.packet_id, "P25-BIO-SEQUENCE-FOUNDATION-001");
        assert_eq!(packet.stage, "foundation_freeze");
        assert_eq!(packet.version_semantics, "bio.sequence.foundation.v1");
        assert_eq!(
            packet.formal_objects.len(),
            packet.freeze_readiness_report.formal_object_count
        );
        assert_eq!(
            packet.workflow_contracts.len(),
            packet.freeze_readiness_report.workflow_count
        );
        assert_eq!(packet.acceptance_samples.len(), 4);
        assert_eq!(
            packet.integration_targets,
            packet.workspace_entry.integration_targets
        );
        assert_eq!(packet.workspace_entry.packet_id, packet.packet_id);
        assert!(packet
            .acceptance_samples
            .iter()
            .all(|sample| sample.is_public));
        assert_eq!(
            packet.workspace_entry.acceptance_sample_ids,
            packet
                .acceptance_samples
                .iter()
                .map(|sample| sample.sample_id.clone())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            packet.workspace_entry.public_sample_ids,
            vec![
                "genome_reference_fasta_public".to_string(),
                "genome_reads_fastq_public".to_string(),
                "transcriptome_reads_fastq_public".to_string(),
            ]
        );
        assert!(
            !packet.workspace_entry.asset_path.contains('#'),
            "public workspace asset path should stay on the plain manifest file path"
        );
        assert!(packet
            .public_capabilities
            .contains(&"detect_input_route".to_string()));
        assert!(packet
            .asset_manifest
            .iter()
            .any(|entry| entry.asset_name == "bio_sequence_foundation_freeze_manifest"));
    }

    #[test]
    fn foundation_packet_json_exposes_workspace_and_readiness_sections() {
        let packet = hala_bio_sequence_foundation_packet();
        let json = hala_bio_sequence_foundation_packet_json();

        assert!(json.contains("\"foundation_manifest\""));
        assert!(json.contains("\"freeze_readiness_report\""));
        assert!(json.contains("\"workspace_entry\""));
        assert!(json.contains("\"asset_manifest\""));
        assert!(json.contains(&format!("\"packet_id\": \"{}\"", packet.packet_id)));
        assert!(json.contains(&packet.workspace_entry.entry_id));
    }

    #[test]
    fn foundation_manifest_json_exposes_archive_ready_sections() {
        let json = hala_bio_sequence_foundation_manifest_json();

        assert!(json.contains("\"foundation_packet\""));
        assert!(json.contains("\"acceptance_evaluation\""));
        assert!(json.contains("\"workspace_entry\""));
        assert!(json.contains("\"asset_manifest\""));
        assert!(json.contains("\"public_sample_ids\""));
        assert!(json.contains("\"delivery_coverage\""));
        assert!(json.contains("\"freeze_readiness_report\""));
        assert!(json.contains("\"hardware_evaluation_lanes\""));
        assert!(json.contains("\"workflow_contracts\""));
        assert!(json.contains("\"archive_records\""));
        assert!(json.contains("\"packet_id\": \"P25-BIO-SEQUENCE-FOUNDATION-001\""));
    }

    #[test]
    fn public_workspace_json_helpers_match_archived_public_contract() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system time should be after the unix epoch")
            .as_nanos();
        let root = env::temp_dir().join(format!(
            "hala_bio_sequence_public_json_helpers_{}_{}",
            process::id(),
            unique
        ));

        let _ = fs::remove_dir_all(&root);
        let written = hala_bio_sequence_archive_public_workspace(&root)
            .expect("bio sequence public workspace archive should be materialized");
        let archived_packet = fs::read_to_string(root.join("foundation_packet.json"))
            .expect("public foundation packet should be readable");
        let archived_manifest = fs::read_to_string(root.join("foundation_manifest.json"))
            .expect("public foundation manifest should be readable");
        let archived_acceptance = fs::read_to_string(root.join("acceptance_evaluation.json"))
            .expect("public acceptance evaluation should be readable");
        let archived_workspace = fs::read_to_string(root.join("workspace_entry.json"))
            .expect("public workspace entry should be readable");

        assert!(written.contains_key("foundation_packet"));
        assert!(written.contains_key("foundation_manifest"));
        assert!(written.contains_key("acceptance_evaluation"));
        assert!(written.contains_key("workspace_entry"));
        assert_eq!(
            hala_bio_sequence_public_foundation_packet_json(),
            archived_packet
        );
        assert_eq!(
            hala_bio_sequence_public_foundation_manifest_json(),
            archived_manifest
        );
        assert_eq!(
            hala_bio_sequence_public_acceptance_evaluation_json(),
            archived_acceptance
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_json(),
            archived_workspace
        );
        assert!(!archived_acceptance.contains("\"diagnostics\""));
        assert!(!archived_manifest.contains("\"raw_vcf_bridge_internal\""));
        assert!(!archived_manifest.contains("\"raw_fasta_index_bridge_internal\""));

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn acceptance_evaluation_matches_frozen_manifest_contract() {
        let evaluation = hala_bio_sequence_acceptance_evaluation();
        let json = hala_bio_sequence_acceptance_evaluation_json(&evaluation);
        let raw_variant_report = evaluation
            .sample_reports
            .iter()
            .find(|report| report.sample_id == "raw_vcf_bridge_internal")
            .expect("raw variant bridge report should exist");

        assert!(evaluation.passed);
        assert!(evaluation.failing_gate_ids.is_empty());
        assert_eq!(
            evaluation.sample_reports.len(),
            hala_bio_sequence_acceptance_samples().len()
        );
        assert_eq!(
            evaluation.metrics.get("public_case_pass_ratio").copied(),
            Some(1.0)
        );
        assert_eq!(
            evaluation
                .metrics
                .get("formal_output_traceability_ratio")
                .copied(),
            Some(1.0)
        );
        assert_eq!(raw_variant_report.observed_object_kind, "raw_variant");
        assert_eq!(raw_variant_report.observed_asset_kind, "unknown");
        assert!(raw_variant_report.observed_bridge_required);
        assert!(json.contains("\"metrics\""));
        assert!(json.contains("\"sample_reports\""));
        assert!(json.contains("\"HALA_BIO_ACCEPTANCE_SUITE_PASSED\""));
    }

    #[test]
    fn archive_workspace_writes_foundation_manifest_payload() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system time should be after the unix epoch")
            .as_nanos();
        let root = env::temp_dir().join(format!(
            "hala_bio_sequence_archive_workspace_{}_{}",
            process::id(),
            unique
        ));
        let expected_manifest = hala_bio_sequence_foundation_manifest_json();
        let expected_acceptance = hala_bio_sequence_acceptance_evaluation_json(
            &hala_bio_sequence_acceptance_evaluation(),
        );

        let _ = fs::remove_dir_all(&root);
        let written = hala_bio_sequence_archive_workspace(&root)
            .expect("bio sequence workspace archive should be materialized");
        let manifest_path = PathBuf::from(
            written
                .get("foundation_manifest")
                .cloned()
                .expect("foundation manifest path should be recorded"),
        );
        let manifest_text = fs::read_to_string(&manifest_path)
            .expect("foundation manifest payload should be readable");
        let acceptance_path = PathBuf::from(
            written
                .get("acceptance_evaluation")
                .cloned()
                .expect("acceptance evaluation path should be recorded"),
        );
        let acceptance_text = fs::read_to_string(&acceptance_path)
            .expect("acceptance evaluation payload should be readable");

        assert_eq!(manifest_path, root.join("foundation_manifest.json"));
        assert_eq!(acceptance_path, root.join("acceptance_evaluation.json"));
        assert_eq!(manifest_text, expected_manifest);
        assert_eq!(acceptance_text, expected_acceptance);
        assert!(written.contains_key("foundation_packet"));
        assert!(written.contains_key("acceptance_evaluation"));
        assert!(written.contains_key("delivery_coverage"));
        assert!(written.contains_key("freeze_readiness_report"));
        assert!(written.contains_key("workspace_entry"));

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn archive_public_workspace_filters_internal_validation_sample_reports() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system time should be after the unix epoch")
            .as_nanos();
        let root = env::temp_dir().join(format!(
            "hala_bio_sequence_archive_public_workspace_{}_{}",
            process::id(),
            unique
        ));

        let _ = fs::remove_dir_all(&root);
        let written = hala_bio_sequence_archive_public_workspace(&root)
            .expect("bio sequence public workspace archive should be materialized");
        let packet = hala_bio_sequence_foundation_packet();
        let acceptance_text = fs::read_to_string(root.join("acceptance_evaluation.json"))
            .expect("public acceptance evaluation should be readable");
        let workspace_entry_text = fs::read_to_string(root.join("workspace_entry.json"))
            .expect("public workspace entry should be readable");
        let foundation_packet_text = fs::read_to_string(root.join("foundation_packet.json"))
            .expect("public foundation packet should be readable");
        let foundation_manifest_text = fs::read_to_string(root.join("foundation_manifest.json"))
            .expect("public foundation manifest should be readable");
        let expected_workspace_keys: BTreeSet<String> = [
            "acceptance_sample_ids",
            "asset_path",
            "entry_id",
            "formal_output_inventory",
            "integration_targets",
            "packet_id",
            "public_sample_ids",
        ]
        .into_iter()
        .map(|key| key.to_string())
        .collect();
        let expected_acceptance_keys: BTreeSet<String> =
            ["failing_gate_ids", "metrics", "passed", "sample_reports"]
                .into_iter()
                .map(|key| key.to_string())
                .collect();
        let expected_archive_asset_path =
            hala_bio_sequence_asset_path("bio_sequence_formal_asset_archive")
                .expect("public formal archive asset should resolve to a file path");
        let expected_protein_workspace_path =
            "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public";
        let expected_transcriptome_workspace_path =
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public";
        let expected_sequence_index_workspace_path =
            "project://bio_sequence_foundation/genome_variant_analysis/sequence_index_repository_public";
        let expected_variant_package_workspace_path =
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public";
        let inventory_objects =
            hala_bio_sequence_object_array(&workspace_entry_text, "formal_output_inventory");
        let formal_output_inventory = hala_bio_sequence_public_formal_output_inventory();
        let workspace_asset_path =
            hala_bio_sequence_json_string_field_owned(&workspace_entry_text, "asset_path")
                .expect("public workspace entry should carry a plain asset path");
        let public_sample_ids =
            hala_bio_sequence_json_string_array_field(&workspace_entry_text, "public_sample_ids")
                .expect("public workspace entry should list public sample ids");
        let acceptance_sample_ids = hala_bio_sequence_json_string_array_field(
            &workspace_entry_text,
            "acceptance_sample_ids",
        )
        .expect("public workspace entry should list acceptance sample ids");
        let acceptance_sample_reports =
            hala_bio_sequence_object_array(&acceptance_text, "sample_reports");
        let foundation_packet_keys = hala_bio_sequence_json_object_keys(&foundation_packet_text);
        let foundation_manifest_keys =
            hala_bio_sequence_json_object_keys(&foundation_manifest_text);

        assert!(written.contains_key("acceptance_evaluation"));
        assert!(written.contains_key("workspace_entry"));
        assert!(written.contains_key("foundation_packet"));
        assert_eq!(
            hala_bio_sequence_json_object_keys(&workspace_entry_text),
            expected_workspace_keys
        );
        assert_eq!(
            hala_bio_sequence_json_object_keys(&acceptance_text),
            expected_acceptance_keys
        );
        assert_eq!(public_sample_ids, packet.workspace_entry.public_sample_ids);
        assert_eq!(
            acceptance_sample_ids,
            packet
                .acceptance_samples
                .iter()
                .map(|sample| sample.sample_id.clone())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            workspace_asset_path,
            hala_bio_sequence_asset_path("bio_sequence_foundation_freeze_manifest")
                .expect("manifest asset path should resolve"),
        );
        assert!(!workspace_asset_path.contains('#'));
        assert_eq!(inventory_objects.len(), 16);
        assert_eq!(formal_output_inventory.len(), inventory_objects.len());
        assert!(formal_output_inventory.iter().any(|item| {
            item.public_sample_id == "protein_metadata_directory_public"
                && item.object_kind == "sample_metadata_directory"
                && item.workspace_path == expected_protein_workspace_path
        }));
        assert!(formal_output_inventory.iter().any(|item| {
            item.public_sample_id == "protein_reference_fasta_public"
                && item.object_kind == "sample_metadata_directory"
        }));
        assert!(formal_output_inventory.iter().any(|item| {
            item.public_sample_id == "transcriptome_qc_report_public"
                && item.object_kind == "qc_report"
                && item.workspace_path == expected_transcriptome_workspace_path
        }));
        assert!(formal_output_inventory.iter().any(|item| {
            item.public_sample_id == "sequence_index_repository_public"
                && item.object_kind == "sequence_index_repository"
                && item.workspace_path == expected_sequence_index_workspace_path
        }));
        assert!(formal_output_inventory.iter().any(|item| {
            item.public_sample_id == "variant_result_package_public"
                && item.object_kind == "variant_result_package"
                && item.workspace_path == expected_variant_package_workspace_path
        }));
        assert!(formal_output_inventory.iter().all(|item| {
            item.archive_asset_path == expected_archive_asset_path
                && item.archive_scope == vec!["view", "reuse", "compare", "archive"]
        }));
        assert!(inventory_objects.iter().all(|item| {
            hala_bio_sequence_json_string_field_owned(item, "archive_asset_path").as_deref()
                == Some(expected_archive_asset_path.as_str())
        }));
        assert!(inventory_objects.iter().any(|item| {
            hala_bio_sequence_json_string_field_owned(item, "public_sample_id").as_deref()
                == Some("protein_metadata_directory_public")
                && hala_bio_sequence_json_string_field_owned(item, "workspace_path").as_deref()
                    == Some(expected_protein_workspace_path)
        }));
        assert!(inventory_objects.iter().all(|item| {
            hala_bio_sequence_json_string_field_owned(item, "workspace_path").is_some()
        }));
        assert!(inventory_objects.iter().all(|item| {
            hala_bio_sequence_json_string_field_owned(item, "archive_asset_path")
                .map(|path| path.ends_with(".json") && !path.contains('#'))
                .unwrap_or(false)
        }));
        assert!(acceptance_text.contains("\"genome_reads_fastq_public\""));
        assert!(!acceptance_text.contains("\"raw_sam_alignment_bridge_internal\""));
        assert!(workspace_entry_text.contains("\"formal_output_inventory\""));
        assert!(workspace_entry_text.contains("\"protein_reference_fasta_public\""));
        assert!(workspace_entry_text.contains("\"sample_metadata_directory\""));
        assert!(workspace_entry_text.contains("\"transcriptome_qc_report_public\""));
        assert!(workspace_entry_text.contains("\"qc_report\""));
        assert!(workspace_entry_text.contains("\"sequence_index_repository_public\""));
        assert!(workspace_entry_text.contains("\"sequence_index_repository\""));
        assert!(workspace_entry_text.contains("\"variant_result_package_public\""));
        assert!(workspace_entry_text.contains("\"variant_result_package\""));
        assert!(!workspace_entry_text.contains("\"raw_vcf_bridge_internal\""));
        assert!(!workspace_entry_text.contains("\"raw_sam_alignment_bridge_internal\""));
        assert!(!hala_bio_sequence_json_object_keys(&acceptance_text).contains("diagnostics"),);
        assert!(acceptance_sample_reports
            .iter()
            .all(|item| !hala_bio_sequence_json_object_keys(item).contains("diagnostics")));
        assert!(!foundation_packet_keys.contains("diagnostics"));
        assert!(!foundation_packet_keys.contains("surface_packet"));
        assert!(!foundation_packet_keys.contains("formal_asset_packs"));
        assert!(!foundation_packet_keys.contains("workflow_asset_packs"));
        assert!(!foundation_packet_text.contains("\"raw_sam_alignment_bridge_internal\""));
        assert!(foundation_manifest_text.contains("\"formal_output_inventory\""));
        assert!(!foundation_manifest_text.contains("\"raw_sam_alignment_bridge_internal\""));
        assert!(!foundation_manifest_keys.contains("archive_records"));
        assert!(!foundation_manifest_keys.contains("archive_asset_packs"));
        assert!(!foundation_manifest_keys.contains("workflow_asset_packs"));
        assert!(!foundation_manifest_keys.contains("formal_asset_packs"));
        assert!(!foundation_manifest_keys.contains("archive_validation"));
        assert!(!foundation_manifest_keys.contains("surface_packet"));

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn public_workspace_accessors_align_with_public_contract() {
        let packet = hala_bio_sequence_foundation_packet();
        let entry = hala_bio_sequence_public_workspace_entry();
        let delivery_coverage = hala_bio_sequence_public_delivery_coverage();
        let freeze_readiness_report = hala_bio_sequence_public_freeze_readiness_report();
        let acceptance_sample_ids = hala_bio_sequence_acceptance_sample_ids();
        let integration_targets = hala_bio_sequence_public_workspace_integration_targets();
        let public_sample_ids = hala_bio_sequence_public_sample_ids();

        assert_eq!(entry.entry_id, packet.workspace_entry.entry_id);
        assert_eq!(entry.packet_id, packet.packet_id);
        assert_eq!(entry.public_sample_ids, public_sample_ids);
        assert_eq!(entry.acceptance_sample_ids, acceptance_sample_ids);
        assert_eq!(
            entry.formal_output_inventory,
            hala_bio_sequence_public_formal_output_inventory()
        );
        assert_eq!(entry.integration_targets, packet.integration_targets);
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_id(),
            entry.entry_id
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_packet_id(),
            entry.packet_id
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_asset_path(),
            entry.asset_path
        );
        assert_eq!(
            public_sample_ids,
            vec![
                "genome_reference_fasta_public".to_string(),
                "genome_reads_fastq_public".to_string(),
                "transcriptome_reads_fastq_public".to_string(),
                "protein_reference_fasta_public".to_string(),
                "protein_metadata_directory_public".to_string(),
                "transcriptome_qc_report_public".to_string(),
                "sequence_index_repository_public".to_string(),
                "variant_result_package_public".to_string(),
            ]
        );
        assert_eq!(
            hala_bio_sequence_public_sample_id_count(),
            public_sample_ids.len()
        );
        assert_eq!(
            hala_bio_sequence_public_sample_id_get(0),
            Some("genome_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_sample_id_get(public_sample_ids.len() - 1),
            Some("variant_result_package_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_sample_id_get(public_sample_ids.len()),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_sample_id_find("genome_reads_fastq_public"),
            Some("genome_reads_fastq_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_sample_id_find("protein_reference_fasta_public"),
            Some("protein_reference_fasta_public".to_string())
        );
        assert_eq!(hala_bio_sequence_public_sample_id_find(""), None);
        assert_eq!(
            acceptance_sample_ids,
            vec![
                "genome_reference_fasta_public".to_string(),
                "genome_reads_fastq_public".to_string(),
                "transcriptome_reads_fastq_public".to_string(),
                "protein_reference_fasta_public".to_string(),
            ]
        );
        assert_eq!(
            hala_bio_sequence_acceptance_sample_id_count(),
            acceptance_sample_ids.len()
        );
        assert_eq!(
            hala_bio_sequence_acceptance_sample_id_get(0),
            Some("genome_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_acceptance_sample_id_get(acceptance_sample_ids.len() - 1),
            Some("protein_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_acceptance_sample_id_get(acceptance_sample_ids.len()),
            None
        );
        assert_eq!(
            hala_bio_sequence_acceptance_sample_id_find("protein_reference_fasta_public"),
            Some("protein_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_acceptance_sample_id_find("raw_sam_alignment_bridge_internal"),
            None
        );
        assert_eq!(integration_targets, packet.integration_targets);
        assert_eq!(
            hala_bio_sequence_public_workspace_integration_target_count(),
            integration_targets.len()
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_integration_target_get(0),
            Some("desktop_workspace".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_integration_target_get(
                integration_targets.len() - 1
            ),
            Some("database".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_integration_target_get(integration_targets.len()),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_integration_target_find("reporting"),
            Some("reporting".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_integration_target_find("unknown_target"),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_integration_target_find(""),
            None
        );
        assert_eq!(delivery_coverage, packet.delivery_coverage);
        assert_eq!(freeze_readiness_report, packet.freeze_readiness_report);
        assert!(!entry.asset_path.contains('#'));
    }

    #[test]
    fn public_workspace_entry_scoped_helpers_align_with_embedded_lists() {
        let entry = hala_bio_sequence_public_workspace_entry();
        let qc_report = hala_bio_sequence_public_workspace_entry_formal_output_find(
            "transcriptome_qc_report_public",
            Some("qc_report"),
        )
        .expect("public transcriptome report should resolve from the entry-scoped helper");
        let variant_package = hala_bio_sequence_public_workspace_entry_formal_output_find(
            "variant_result_package_public",
            None,
        )
        .expect("public variant package should resolve from the entry-scoped helper");

        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_ids(),
            entry.public_sample_ids
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_id_count(),
            entry.public_sample_ids.len()
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_id_get(0),
            Some("genome_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_id_get(
                entry.public_sample_ids.len() - 1
            ),
            Some("variant_result_package_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_id_get(
                entry.public_sample_ids.len()
            ),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_id_find(
                "genome_reads_fastq_public"
            ),
            Some("genome_reads_fastq_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_id_find(
                "protein_reference_fasta_public"
            ),
            Some("protein_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_public_sample_id_find(""),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_ids(),
            entry.acceptance_sample_ids
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_id_count(),
            entry.acceptance_sample_ids.len()
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_id_get(0),
            Some("genome_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_id_get(
                entry.acceptance_sample_ids.len() - 1
            ),
            Some("protein_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_id_get(
                entry.acceptance_sample_ids.len()
            ),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_id_find(
                "protein_reference_fasta_public"
            ),
            Some("protein_reference_fasta_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_id_find(
                "missing_acceptance"
            ),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_acceptance_sample_id_find(""),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_inventory(),
            entry.formal_output_inventory
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_count(),
            entry.formal_output_inventory.len()
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_get(0),
            entry.formal_output_inventory.first().cloned()
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_get(
                entry.formal_output_inventory.len() - 1
            ),
            entry.formal_output_inventory.last().cloned()
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_get(
                entry.formal_output_inventory.len()
            ),
            None
        );
        assert_eq!(qc_report.display_name, "Transcriptome QC Report");
        assert_eq!(qc_report.template_id, "template.qc_report.core");
        assert_eq!(variant_package.object_kind, "variant_result_package");
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_find(
                "transcriptome_qc_report_public",
                Some("sequence_batch"),
            ),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_find(
                "missing_public_output",
                None,
            ),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_formal_output_find("", None),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_targets(),
            entry.integration_targets
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_target_count(),
            entry.integration_targets.len()
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_target_get(0),
            Some("desktop_workspace".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_target_get(
                entry.integration_targets.len() - 1
            ),
            Some("database".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_target_get(
                entry.integration_targets.len()
            ),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_target_find("reporting"),
            Some("reporting".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_target_find("missing_target"),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_workspace_entry_integration_target_find(""),
            None
        );
    }

    #[test]
    fn archive_foundation_writes_prefixed_payloads() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system time should be after the unix epoch")
            .as_nanos();
        let root = env::temp_dir().join(format!(
            "hala_bio_sequence_archive_foundation_{}_{}",
            process::id(),
            unique
        ));

        let _ = fs::remove_dir_all(&root);
        let written = hala_bio_sequence_archive_foundation(&root)
            .expect("bio sequence foundation archive should be materialized");

        assert_eq!(
            PathBuf::from(
                written
                    .get("foundation_manifest")
                    .cloned()
                    .expect("foundation manifest should be written"),
            ),
            root.join("bio_sequence_foundation_manifest.json")
        );
        assert_eq!(
            PathBuf::from(
                written
                    .get("acceptance_evaluation")
                    .cloned()
                    .expect("acceptance evaluation should be written"),
            ),
            root.join("bio_sequence_acceptance_evaluation.json")
        );
        assert_eq!(
            PathBuf::from(
                written
                    .get("foundation_packet")
                    .cloned()
                    .expect("foundation packet should be written"),
            ),
            root.join("bio_sequence_foundation_packet.json")
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn public_formal_output_find_supports_precise_workspace_lookup() {
        let inventory = hala_bio_sequence_public_formal_output_inventory();
        let report =
            hala_bio_sequence_public_formal_output_find("transcriptome_qc_report_public", None)
                .expect("public transcriptome report should resolve");
        let protein_metadata_directory = hala_bio_sequence_public_formal_output_find(
            "protein_metadata_directory_public",
            Some("sample_metadata_directory"),
        )
        .expect("public protein metadata directory should resolve");
        let index_repository = hala_bio_sequence_public_formal_output_find(
            "genome_reads_fastq_public",
            Some("sequence_index_repository"),
        )
        .expect("public genome reads index repository should resolve");
        let variant_package = hala_bio_sequence_public_formal_output_find(
            "variant_result_package_public",
            Some("variant_result_package"),
        )
        .expect("public variant package should resolve");
        let expected_report_workspace_path =
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public";
        let expected_index_workspace_path =
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public";
        let expected_variant_workspace_path =
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public";

        assert_eq!(
            hala_bio_sequence_public_formal_output_count(),
            inventory.len()
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_get(0),
            inventory.first().cloned()
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_get(inventory.len() - 1),
            inventory.last().cloned()
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_get(inventory.len()),
            None
        );
        assert_eq!(report.object_kind, "qc_report");
        assert_eq!(report.template_id, "template.qc_report.core");
        assert_eq!(report.workspace_path, expected_report_workspace_path);
        assert_eq!(
            protein_metadata_directory.workspace_path,
            "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public"
        );
        assert_eq!(index_repository.object_kind, "sequence_index_repository");
        assert_eq!(
            index_repository.template_id,
            "template.sequence_index_repository.core"
        );
        assert_eq!(index_repository.workspace_path, expected_index_workspace_path);
        assert_eq!(variant_package.object_kind, "variant_result_package");
        assert_eq!(variant_package.workspace_path, expected_variant_workspace_path);
        assert!(hala_bio_sequence_public_formal_output_find(
            "genome_reads_fastq_public",
            Some("unknown_object_kind"),
        )
        .is_none());
        assert!(
            hala_bio_sequence_public_formal_output_find("missing_public_sample", None).is_none()
        );
    }

    #[test]
    fn public_formal_output_sample_helpers_freeze_public_output_cases() {
        let sample_ids = hala_bio_sequence_public_formal_output_sample_ids();
        let samples = hala_bio_sequence_public_formal_output_samples();
        let protein_metadata =
            hala_bio_sequence_public_formal_output_sample("protein_metadata_directory_public")
                .expect("public protein metadata directory sample should resolve");
        let transcriptome_report =
            hala_bio_sequence_public_formal_output_sample("transcriptome_qc_report_public")
                .expect("public transcriptome qc report sample should resolve");
        let sequence_index =
            hala_bio_sequence_public_formal_output_sample("sequence_index_repository_public")
                .expect("public sequence index sample should resolve");
        let variant_package =
            hala_bio_sequence_public_formal_output_sample("variant_result_package_public")
                .expect("public variant package sample should resolve");
        let expected_transcriptome_workspace_path =
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public";
        let expected_sequence_index_workspace_path =
            "project://bio_sequence_foundation/genome_variant_analysis/sequence_index_repository_public";
        let expected_variant_workspace_path =
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public";

        assert_eq!(
            sample_ids,
            vec![
                "protein_metadata_directory_public".to_string(),
                "transcriptome_qc_report_public".to_string(),
                "sequence_index_repository_public".to_string(),
                "variant_result_package_public".to_string(),
            ]
        );
        assert_eq!(
            samples
                .iter()
                .map(|sample| sample.sample_id.clone())
                .collect::<Vec<_>>(),
            sample_ids
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_count(),
            samples.len()
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_get(0),
            samples.first().cloned()
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_get(samples.len() - 1),
            samples.last().cloned()
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_get(samples.len()),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_id_count(),
            sample_ids.len()
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_id_get(0),
            Some("protein_metadata_directory_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_id_get(sample_ids.len() - 1),
            Some("variant_result_package_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_id_get(sample_ids.len()),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_id_find(
                "sequence_index_repository_public"
            ),
            Some("sequence_index_repository_public".to_string())
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_id_find("missing_public_output"),
            None
        );
        assert_eq!(
            hala_bio_sequence_public_formal_output_sample_id_find(""),
            None
        );
        assert_eq!(
            protein_metadata.expected_object_kind,
            "sample_metadata_directory"
        );
        assert_eq!(
            protein_metadata.template_id,
            "template.sample_metadata_directory.core"
        );
        assert_eq!(
            protein_metadata.workspace_path,
            "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public"
        );
        assert_eq!(transcriptome_report.expected_object_kind, "qc_report");
        assert_eq!(transcriptome_report.template_id, "template.qc_report.core");
        assert_eq!(
            transcriptome_report.workspace_path,
            expected_transcriptome_workspace_path
        );
        assert_eq!(
            sequence_index.expected_object_kind,
            "sequence_index_repository"
        );
        assert_eq!(
            sequence_index.workspace_path,
            expected_sequence_index_workspace_path
        );
        assert_eq!(
            variant_package.expected_object_kind,
            "variant_result_package"
        );
        assert_eq!(variant_package.workspace_path, expected_variant_workspace_path);
        assert!(hala_bio_sequence_public_formal_output_sample("missing_public_output").is_none());
        assert!(hala_bio_sequence_public_formal_output_sample("").is_none());
        let public_sample_ids: BTreeSet<String> =
            hala_bio_sequence_public_sample_ids().into_iter().collect();
        assert!(sample_ids
            .iter()
            .all(|sample_id| public_sample_ids.contains(sample_id)));
    }

    #[test]
    fn bio_lookup_helpers_resolve_known_records() {
        let gate = hala_bio_sequence_acceptance_gate("bio_correctness_public_cases")
            .expect("gate should exist");
        let sample = hala_bio_sequence_acceptance_sample("genome_reads_fastq_public")
            .expect("sample should exist");
        let raw_alignment_sample =
            hala_bio_sequence_acceptance_sample("raw_sam_alignment_bridge_internal")
                .expect("raw alignment bridge sample should exist");
        let raw_bcf_sample = hala_bio_sequence_acceptance_sample("raw_bcf_bridge_internal")
            .expect("raw bcf bridge sample should exist");
        let formal_object = hala_bio_sequence_formal_object("sequence_index_repository")
            .expect("formal object should exist");
        let formal_pack = hala_bio_sequence_formal_asset_pack("pack.qc_and_index_workspace")
            .expect("formal asset pack should exist");
        let workflow = hala_bio_sequence_workflow_contract("quality_control_and_preprocessing")
            .expect("workflow should exist");
        let template = hala_bio_sequence_template_asset("template.qc_report.core")
            .expect("template should exist");
        let archive_record =
            hala_bio_sequence_archive_record("archive.qc_report.transcriptome_reads_fastq_public")
                .expect("archive record should exist");
        let raw_gzip_archive = hala_bio_sequence_archive_record(
            "archive.sequence_index_repository.raw_gzip_index_bridge_internal",
        )
        .expect("raw gzip archive record should exist");
        let workflow_pack = hala_bio_sequence_workflow_asset_pack(
            "workflow_pack.transcriptome_single_cell_analysis.public_outputs",
        )
        .expect("workflow asset pack should exist");
        let bridge = hala_bio_sequence_external_bridge("index_bridge_fai_gzi")
            .expect("external bridge should exist");
        let promotion_rule = hala_bio_sequence_promotion_rule("variant_package_generation")
            .expect("promotion rule should exist");
        let deliverable = hala_bio_sequence_stage_deliverable("deliverable.templates.workspace")
            .expect("stage deliverable should exist");

        assert_eq!(gate.metric_id, "public_case_pass_ratio");
        assert_eq!(sample.template_id, "template.sequence_batch.core");
        assert_eq!(raw_alignment_sample.expected_object_kind, "raw_alignment");
        assert!(raw_alignment_sample.expected_bridge_required);
        assert_eq!(raw_bcf_sample.expected_object_kind, "raw_variant");
        assert!(raw_bcf_sample.expected_bridge_required);
        assert!(formal_object
            .integration_targets
            .contains(&"desktop_workspace".to_string()));
        assert!(formal_pack
            .required_by_workflows
            .contains(&"quality_control_and_preprocessing".to_string()));
        assert!(workflow.outputs.contains(&"qc_report".to_string()));
        assert_eq!(template.workflow_id, "quality_control_and_preprocessing");
        assert_eq!(archive_record.template_id, "template.qc_report.core");
        assert!(raw_gzip_archive
            .required_diagnostic_tags
            .contains(&"index.bridge.completed".to_string()));
        assert!(workflow_pack
            .record_ids
            .contains(&"archive.qc_report.transcriptome_reads_fastq_public".to_string()));
        assert_eq!(bridge.upstream, "FAI/GZI raw index inputs");
        assert_eq!(promotion_rule.target_stage, "performance_closure");
        assert_eq!(deliverable.category, "template");
    }

    #[test]
    fn bio_lookup_helpers_return_none_for_unknown_ids() {
        assert!(hala_bio_sequence_acceptance_gate("missing.gate").is_none());
        assert!(hala_bio_sequence_acceptance_sample("missing.sample").is_none());
        assert!(hala_bio_sequence_formal_object("missing.object").is_none());
        assert!(hala_bio_sequence_formal_asset_pack("missing.pack").is_none());
        assert!(hala_bio_sequence_workflow_contract("missing.workflow").is_none());
        assert!(hala_bio_sequence_template_asset("missing.template").is_none());
        assert!(hala_bio_sequence_archive_record("missing.record").is_none());
        assert!(hala_bio_sequence_workflow_asset_pack("missing.workflow_pack").is_none());
        assert!(hala_bio_sequence_external_bridge("missing.bridge").is_none());
        assert!(hala_bio_sequence_promotion_rule("missing.rule").is_none());
        assert!(hala_bio_sequence_stage_deliverable("missing.deliverable").is_none());
    }
}
