//! HaLa Simulate — Monte Carlo, stochastic processes, agent-based models

use std::f64::consts::PI;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSimulateBlockDiagramCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSimulateFrozenAssetDescriptor {
    pub asset_id: &'static str,
    pub template_id: Option<&'static str>,
    pub commitment: HalaSimulateBlockDiagramCommitmentLevel,
    pub file_name: &'static str,
    pub file_asset: &'static str,
}

pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_FREEZE_ASSET: &str =
    "blockdiagram_foundation_freeze.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_ASSET: &str =
    "blockdiagram_foundation_packet.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_ASSET: &str =
    "blockdiagram_foundation_boundary.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_MANIFEST_ASSET: &str =
    "blockdiagram_foundation_manifest.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_ASSET: &str =
    "blockdiagram_foundation_workspace_entry.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_ACCEPTANCE_EVALUATION_ASSET: &str =
    "blockdiagram_acceptance_evaluation.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_ASSET: &str =
    "blockdiagram_teaching_sample.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_ASSET: &str =
    "blockdiagram_research_sample.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_ASSET: &str =
    "blockdiagram_hardware_promotion_evaluation.json";

pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_FREEZE_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_MANIFEST_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_ACCEPTANCE_EVALUATION_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json";
pub const HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_FILE_ASSET: &str =
    "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json";

pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_foundation_freeze.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_foundation_packet.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_foundation_boundary.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_MANIFEST_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_foundation_manifest.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_foundation_workspace_entry.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_ACCEPTANCE_EVALUATION_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_acceptance_evaluation.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_teaching_sample.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_research_sample.json");
pub const HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_JSON: &str =
    include_str!("../freeze-stage/blockdiagram_hardware_promotion_evaluation.json");

pub const HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_NAMES: [&str; 9] = [
    "foundation_freeze",
    "foundation_packet",
    "foundation_boundary",
    "foundation_manifest",
    "foundation_workspace_entry",
    "acceptance_evaluation",
    "teaching_sample",
    "research_sample",
    "hardware_promotion_evaluation",
];

pub const HALA_SIMULATE_BLOCKDIAGRAM_SAMPLE_NAMES: [&str; 3] = [
    "teaching_sample",
    "research_sample",
    "hardware_promotion_evaluation",
];

pub const HALA_SIMULATE_BLOCKDIAGRAM_PUBLIC_SAMPLE_NAMES: [&str; 2] =
    ["teaching_sample", "research_sample"];

pub const HALA_SIMULATE_BLOCKDIAGRAM_INTERNAL_VALIDATION_SAMPLE_NAMES: [&str; 1] =
    ["hardware_promotion_evaluation"];

pub const HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS: [HalaSimulateFrozenAssetDescriptor;
    9] = [
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "foundation_freeze",
        template_id: None,
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_FREEZE_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_FREEZE_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "foundation_packet",
        template_id: None,
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "foundation_boundary",
        template_id: None,
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "foundation_manifest",
        template_id: None,
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_MANIFEST_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_MANIFEST_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "foundation_workspace_entry",
        template_id: None,
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "acceptance_evaluation",
        template_id: None,
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_ACCEPTANCE_EVALUATION_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_ACCEPTANCE_EVALUATION_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "teaching_sample",
        template_id: Some("blockdiagram_teaching_sample"),
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "research_sample",
        template_id: Some("blockdiagram_research_sample"),
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "hardware_promotion_evaluation",
        template_id: Some("blockdiagram_hardware_promotion_evaluation"),
        commitment: HalaSimulateBlockDiagramCommitmentLevel::InternalValidation,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_FILE_ASSET,
    },
];

pub const HALA_SIMULATE_BLOCKDIAGRAM_PUBLIC_SAMPLE_DESCRIPTORS: [HalaSimulateFrozenAssetDescriptor;
    2] = [
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "teaching_sample",
        template_id: Some("blockdiagram_teaching_sample"),
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_FILE_ASSET,
    },
    HalaSimulateFrozenAssetDescriptor {
        asset_id: "research_sample",
        template_id: Some("blockdiagram_research_sample"),
        commitment: HalaSimulateBlockDiagramCommitmentLevel::PublicMainline,
        file_name: HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_ASSET,
        file_asset: HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_FILE_ASSET,
    },
];

pub const HALA_SIMULATE_BLOCKDIAGRAM_INTERNAL_VALIDATION_SAMPLE_DESCRIPTORS:
    [HalaSimulateFrozenAssetDescriptor; 1] = [HalaSimulateFrozenAssetDescriptor {
    asset_id: "hardware_promotion_evaluation",
    template_id: Some("blockdiagram_hardware_promotion_evaluation"),
    commitment: HalaSimulateBlockDiagramCommitmentLevel::InternalValidation,
    file_name: HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_ASSET,
    file_asset: HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_FILE_ASSET,
}];

fn hala_simulate_blockdiagram_asset_payload_by_id(asset_id: &str) -> Option<&'static str> {
    match asset_id {
        "foundation_freeze" => Some(HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_FREEZE_JSON),
        "foundation_packet" => Some(HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_JSON),
        "foundation_boundary" => Some(HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_JSON),
        "foundation_manifest" => Some(HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_MANIFEST_JSON),
        "foundation_workspace_entry" => {
            Some(HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_JSON)
        }
        "acceptance_evaluation" => Some(HALA_SIMULATE_BLOCKDIAGRAM_ACCEPTANCE_EVALUATION_JSON),
        "teaching_sample" => Some(HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_JSON),
        "research_sample" => Some(HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_JSON),
        "hardware_promotion_evaluation" => {
            Some(HALA_SIMULATE_BLOCKDIAGRAM_HARDWARE_PROMOTION_EVALUATION_JSON)
        }
        _ => None,
    }
}

fn hala_simulate_is_json_whitespace(value: u8) -> bool {
    matches!(value, b' ' | b'\t' | b'\r' | b'\n')
}

fn hala_simulate_next_json_compare_byte(
    bytes: &[u8],
    index: &mut usize,
    in_string: &mut bool,
    escape_next: &mut bool,
) -> Option<u8> {
    while *index < bytes.len() {
        let value = bytes[*index];
        *index += 1;

        if *in_string {
            if *escape_next {
                *escape_next = false;
                return Some(value);
            }
            if value == b'\\' {
                *escape_next = true;
                return Some(value);
            }
            if value == b'"' {
                *in_string = false;
            }
            return Some(value);
        }

        if hala_simulate_is_json_whitespace(value) {
            continue;
        }
        if value == b'"' {
            *in_string = true;
        }
        return Some(value);
    }

    None
}

fn hala_simulate_json_equivalent(lhs: &str, rhs: &str) -> bool {
    let lhs_bytes = lhs.as_bytes();
    let rhs_bytes = rhs.as_bytes();
    let mut lhs_index = 0;
    let mut rhs_index = 0;
    let mut lhs_in_string = false;
    let mut rhs_in_string = false;
    let mut lhs_escape_next = false;
    let mut rhs_escape_next = false;

    loop {
        let lhs_value = hala_simulate_next_json_compare_byte(
            lhs_bytes,
            &mut lhs_index,
            &mut lhs_in_string,
            &mut lhs_escape_next,
        );
        let rhs_value = hala_simulate_next_json_compare_byte(
            rhs_bytes,
            &mut rhs_index,
            &mut rhs_in_string,
            &mut rhs_escape_next,
        );

        if lhs_value != rhs_value {
            return false;
        }
        if lhs_value.is_none() {
            break;
        }
    }

    !lhs_in_string && !rhs_in_string && !lhs_escape_next && !rhs_escape_next
}

fn hala_simulate_relative_file_asset_path(file_asset: &'static str) -> &'static str {
    file_asset
        .strip_prefix("rsrc/hala-simulate/")
        .unwrap_or(file_asset)
}

fn hala_simulate_output_asset_root(root: Option<&Path>) -> PathBuf {
    match root {
        Some(path) if path.join("freeze-stage").is_dir() => path.to_path_buf(),
        Some(path) => path.join("rsrc").join("hala-simulate"),
        None => PathBuf::from(env!("CARGO_MANIFEST_DIR")),
    }
}

fn hala_simulate_blockdiagram_asset_descriptor_matches(
    descriptor: &HalaSimulateFrozenAssetDescriptor,
    key: &str,
) -> bool {
    if descriptor.asset_id == key
        || descriptor.file_asset == key
        || descriptor.file_name == key
        || hala_simulate_relative_file_asset_path(descriptor.file_asset) == key
    {
        return true;
    }

    if descriptor.template_id == Some(key) {
        return true;
    }

    Path::new(descriptor.file_asset)
        .file_name()
        .and_then(|item| item.to_str())
        == Some(key)
}

pub fn hala_simulate_blockdiagram_frozen_asset_names() -> &'static [&'static str] {
    &HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_NAMES
}

pub fn hala_simulate_blockdiagram_frozen_asset_descriptors(
) -> &'static [HalaSimulateFrozenAssetDescriptor] {
    &HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS
}

pub fn hala_simulate_blockdiagram_frozen_asset_descriptor(
    name: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    let key = name.trim();
    if key.is_empty() {
        return None;
    }
    HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS
        .iter()
        .find(|descriptor| hala_simulate_blockdiagram_asset_descriptor_matches(descriptor, key))
}

pub fn hala_simulate_blockdiagram_frozen_asset_descriptor_from_text(
    asset_text: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    let text = asset_text.trim();
    if text.is_empty() {
        return None;
    }

    HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS
        .iter()
        .find(|descriptor| {
            hala_simulate_blockdiagram_asset_payload_by_id(descriptor.asset_id)
                .is_some_and(|canonical| hala_simulate_json_equivalent(text, canonical))
        })
}

pub fn hala_simulate_blockdiagram_frozen_asset(name: &str) -> Option<&'static str> {
    let descriptor = hala_simulate_blockdiagram_frozen_asset_descriptor(name)?;
    hala_simulate_blockdiagram_asset_payload_by_id(descriptor.asset_id)
}

pub fn hala_simulate_blockdiagram_foundation_freeze_json() -> &'static str {
    HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_FREEZE_JSON
}

pub fn hala_simulate_blockdiagram_foundation_packet_json() -> &'static str {
    HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_JSON
}

pub fn hala_simulate_blockdiagram_foundation_boundary_json() -> &'static str {
    HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_JSON
}

pub fn hala_simulate_blockdiagram_foundation_manifest_json() -> &'static str {
    HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_MANIFEST_JSON
}

pub fn hala_simulate_blockdiagram_foundation_workspace_entry_json() -> &'static str {
    HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_JSON
}

pub fn hala_simulate_blockdiagram_acceptance_evaluation_json() -> &'static str {
    HALA_SIMULATE_BLOCKDIAGRAM_ACCEPTANCE_EVALUATION_JSON
}

pub fn hala_simulate_blockdiagram_sample_names() -> &'static [&'static str] {
    &HALA_SIMULATE_BLOCKDIAGRAM_SAMPLE_NAMES
}

pub fn hala_simulate_blockdiagram_public_sample_names() -> &'static [&'static str] {
    &HALA_SIMULATE_BLOCKDIAGRAM_PUBLIC_SAMPLE_NAMES
}

pub fn hala_simulate_blockdiagram_internal_validation_sample_names() -> &'static [&'static str] {
    &HALA_SIMULATE_BLOCKDIAGRAM_INTERNAL_VALIDATION_SAMPLE_NAMES
}

pub fn hala_simulate_blockdiagram_public_sample_descriptors(
) -> &'static [HalaSimulateFrozenAssetDescriptor] {
    &HALA_SIMULATE_BLOCKDIAGRAM_PUBLIC_SAMPLE_DESCRIPTORS
}

pub fn hala_simulate_blockdiagram_internal_validation_sample_descriptors(
) -> &'static [HalaSimulateFrozenAssetDescriptor] {
    &HALA_SIMULATE_BLOCKDIAGRAM_INTERNAL_VALIDATION_SAMPLE_DESCRIPTORS
}

pub fn hala_simulate_blockdiagram_sample_descriptor(
    name: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    let key = name.trim();
    if key.is_empty() {
        return None;
    }

    HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS
        .iter()
        .filter(|descriptor| descriptor.template_id.is_some())
        .find(|descriptor| hala_simulate_blockdiagram_asset_descriptor_matches(descriptor, key))
}

pub fn hala_simulate_blockdiagram_public_sample_descriptor(
    name: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    let key = name.trim();
    if key.is_empty() {
        return None;
    }

    HALA_SIMULATE_BLOCKDIAGRAM_PUBLIC_SAMPLE_DESCRIPTORS
        .iter()
        .find(|descriptor| hala_simulate_blockdiagram_asset_descriptor_matches(descriptor, key))
}

pub fn hala_simulate_blockdiagram_internal_validation_sample_descriptor(
    name: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    let key = name.trim();
    if key.is_empty() {
        return None;
    }

    HALA_SIMULATE_BLOCKDIAGRAM_INTERNAL_VALIDATION_SAMPLE_DESCRIPTORS
        .iter()
        .find(|descriptor| hala_simulate_blockdiagram_asset_descriptor_matches(descriptor, key))
}

pub fn hala_simulate_blockdiagram_sample_descriptor_from_text(
    asset_text: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    hala_simulate_blockdiagram_frozen_asset_descriptor_from_text(asset_text)
        .filter(|descriptor| descriptor.template_id.is_some())
}

pub fn hala_simulate_blockdiagram_public_sample_descriptor_from_text(
    asset_text: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    hala_simulate_blockdiagram_frozen_asset_descriptor_from_text(asset_text).filter(|descriptor| {
        descriptor.commitment == HalaSimulateBlockDiagramCommitmentLevel::PublicMainline
            && descriptor.template_id.is_some()
    })
}

pub fn hala_simulate_blockdiagram_internal_validation_sample_descriptor_from_text(
    asset_text: &str,
) -> Option<&'static HalaSimulateFrozenAssetDescriptor> {
    hala_simulate_blockdiagram_frozen_asset_descriptor_from_text(asset_text).filter(|descriptor| {
        descriptor.commitment == HalaSimulateBlockDiagramCommitmentLevel::InternalValidation
            && descriptor.template_id.is_some()
    })
}

pub fn hala_simulate_blockdiagram_sample(name: &str) -> Option<&'static str> {
    let descriptor = hala_simulate_blockdiagram_sample_descriptor(name)?;
    hala_simulate_blockdiagram_asset_payload_by_id(descriptor.asset_id)
}

pub fn hala_simulate_blockdiagram_public_sample(name: &str) -> Option<&'static str> {
    let descriptor = hala_simulate_blockdiagram_public_sample_descriptor(name)?;
    hala_simulate_blockdiagram_asset_payload_by_id(descriptor.asset_id)
}

pub fn hala_simulate_blockdiagram_internal_validation_sample(name: &str) -> Option<&'static str> {
    let descriptor = hala_simulate_blockdiagram_internal_validation_sample_descriptor(name)?;
    hala_simulate_blockdiagram_asset_payload_by_id(descriptor.asset_id)
}

pub fn hala_simulate_write_blockdiagram_freeze_stage_assets(
    root: Option<&Path>,
) -> io::Result<Vec<PathBuf>> {
    let asset_root = hala_simulate_output_asset_root(root);
    let mut written = Vec::with_capacity(HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS.len());

    for descriptor in HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS {
        let payload = hala_simulate_blockdiagram_asset_payload_by_id(descriptor.asset_id)
            .ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::InvalidData,
                    format!(
                        "missing bundled simulate blockdiagram asset payload: {}",
                        descriptor.asset_id
                    ),
                )
            })?;
        let output_path = asset_root.join(hala_simulate_relative_file_asset_path(
            descriptor.file_asset,
        ));
        if let Some(parent) = output_path.parent() {
            fs::create_dir_all(parent)?;
        }
        fs::write(&output_path, payload)?;
        written.push(output_path);
    }

    Ok(written)
}

// ── RNG ──

pub struct Rng {
    state: u64,
}
impl Rng {
    pub fn new(seed: u64) -> Self {
        Rng {
            state: seed.wrapping_add(1).max(1),
        }
    }
    pub fn next_u64(&mut self) -> u64 {
        self.state ^= self.state << 13;
        self.state ^= self.state >> 7;
        self.state ^= self.state << 17;
        self.state
    }
    pub fn next_f64(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 / (1u64 << 53) as f64
    }
    pub fn normal(&mut self) -> f64 {
        let u1 = self.next_f64().max(1e-15);
        let u2 = self.next_f64();
        (-2.0 * u1.ln()).sqrt() * (2.0 * PI * u2).cos()
    }
    pub fn uniform(&mut self, a: f64, b: f64) -> f64 {
        a + self.next_f64() * (b - a)
    }
    pub fn exponential(&mut self, rate: f64) -> f64 {
        -self.next_f64().max(1e-15).ln() / rate
    }
    pub fn poisson(&mut self, lambda: f64) -> usize {
        let l = (-lambda).exp();
        let mut k = 0;
        let mut p = 1.0;
        loop {
            k += 1;
            p *= self.next_f64();
            if p < l {
                return k - 1;
            }
        }
    }
}

// ── Monte Carlo integration ──

pub fn mc_integrate<F: Fn(&[f64]) -> f64>(
    f: F,
    bounds: &[(f64, f64)],
    n_samples: usize,
    seed: u64,
) -> (f64, f64) {
    let mut rng = Rng::new(seed);
    let dim = bounds.len();
    let volume: f64 = bounds.iter().map(|(a, b)| b - a).product();
    let mut sum = 0.0;
    let mut sum_sq = 0.0;
    for _ in 0..n_samples {
        let point: Vec<f64> = bounds.iter().map(|(a, b)| rng.uniform(*a, *b)).collect();
        let val = f(&point);
        sum += val;
        sum_sq += val * val;
    }
    let mean = sum / n_samples as f64;
    let var = sum_sq / n_samples as f64 - mean * mean;
    (
        mean * volume,
        (var * volume * volume / n_samples as f64).sqrt(),
    )
}

// ── Stochastic processes ──

pub fn brownian_motion(n_steps: usize, dt: f64, seed: u64) -> Vec<f64> {
    let mut rng = Rng::new(seed);
    let sqrt_dt = dt.sqrt();
    let mut path = vec![0.0];
    for _ in 0..n_steps {
        path.push(path.last().unwrap() + sqrt_dt * rng.normal());
    }
    path
}

pub fn geometric_brownian_motion(
    s0: f64,
    mu: f64,
    sigma: f64,
    dt: f64,
    n_steps: usize,
    seed: u64,
) -> Vec<f64> {
    let mut rng = Rng::new(seed);
    let sqrt_dt = dt.sqrt();
    let mut path = vec![s0];
    for _ in 0..n_steps {
        let s = path.last().unwrap();
        path.push(s * ((mu - 0.5 * sigma * sigma) * dt + sigma * sqrt_dt * rng.normal()).exp());
    }
    path
}

pub fn ornstein_uhlenbeck(
    x0: f64,
    theta: f64,
    mu: f64,
    sigma: f64,
    dt: f64,
    n_steps: usize,
    seed: u64,
) -> Vec<f64> {
    let mut rng = Rng::new(seed);
    let sqrt_dt = dt.sqrt();
    let mut path = vec![x0];
    for _ in 0..n_steps {
        let x = path.last().unwrap();
        path.push(x + theta * (mu - x) * dt + sigma * sqrt_dt * rng.normal());
    }
    path
}

pub fn poisson_process(rate: f64, t_max: f64, seed: u64) -> Vec<f64> {
    let mut rng = Rng::new(seed);
    let mut events = Vec::new();
    let mut t = 0.0;
    loop {
        t += rng.exponential(rate);
        if t > t_max {
            break;
        }
        events.push(t);
    }
    events
}

// ── Markov chain ──

pub fn markov_chain(
    transition: &[Vec<f64>],
    initial_state: usize,
    n_steps: usize,
    seed: u64,
) -> Vec<usize> {
    let mut rng = Rng::new(seed);
    let mut state = initial_state;
    let mut chain = vec![state];
    for _ in 0..n_steps {
        let r = rng.next_f64();
        let mut cum = 0.0;
        for (j, &p) in transition[state].iter().enumerate() {
            cum += p;
            if r < cum {
                state = j;
                break;
            }
        }
        chain.push(state);
    }
    chain
}

// ── Metropolis-Hastings ──

pub fn metropolis_hastings<F: Fn(f64) -> f64>(
    target_log_pdf: F,
    x0: f64,
    proposal_std: f64,
    n_samples: usize,
    seed: u64,
) -> Vec<f64> {
    let mut rng = Rng::new(seed);
    let mut x = x0;
    let mut samples = Vec::with_capacity(n_samples);
    let mut log_px = target_log_pdf(x);
    for _ in 0..n_samples {
        let x_prop = x + proposal_std * rng.normal();
        let log_px_prop = target_log_pdf(x_prop);
        let alpha = (log_px_prop - log_px).min(0.0).exp();
        if rng.next_f64() < alpha {
            x = x_prop;
            log_px = log_px_prop;
        }
        samples.push(x);
    }
    samples
}

// ── Bootstrap ──

pub fn bootstrap_mean(data: &[f64], n_bootstrap: usize, seed: u64) -> (f64, f64) {
    let mut rng = Rng::new(seed);
    let n = data.len();
    let mut means = Vec::with_capacity(n_bootstrap);
    for _ in 0..n_bootstrap {
        let sum: f64 = (0..n).map(|_| data[(rng.next_u64() as usize) % n]).sum();
        means.push(sum / n as f64);
    }
    let mean = means.iter().sum::<f64>() / n_bootstrap as f64;
    let var = means.iter().map(|m| (m - mean).powi(2)).sum::<f64>() / (n_bootstrap - 1) as f64;
    (mean, var.sqrt())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn minify_json_text(text: &str) -> String {
        let mut output = String::with_capacity(text.len());
        let mut in_string = false;
        let mut escape_next = false;

        for value in text.chars() {
            if in_string {
                output.push(value);
                if escape_next {
                    escape_next = false;
                } else if value == '\\' {
                    escape_next = true;
                } else if value == '"' {
                    in_string = false;
                }
                continue;
            }

            if matches!(value, ' ' | '\t' | '\r' | '\n') {
                continue;
            }
            output.push(value);
            if value == '"' {
                in_string = true;
            }
        }

        output
    }

    #[test]
    fn test_blockdiagram_frozen_asset_lookup() {
        assert_eq!(HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_NAMES.len(), 9);
        assert_eq!(HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS.len(), 9);
        assert_eq!(
            hala_simulate_blockdiagram_frozen_asset_names().len(),
            HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_NAMES.len()
        );
        assert_eq!(
            hala_simulate_blockdiagram_frozen_asset_descriptors().len(),
            HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS.len()
        );

        let packet_asset = hala_simulate_blockdiagram_frozen_asset("foundation_packet").unwrap();
        assert!(packet_asset.contains("\"stage\": \"foundation_freeze\""));
        assert!(packet_asset.contains("\"hala_blockdiagram_acceptance_suite\""));

        let manifest_asset =
            hala_simulate_blockdiagram_frozen_asset("blockdiagram_foundation_manifest.json")
                .unwrap();
        assert!(manifest_asset.contains("\"workspace_entry\""));
        assert!(manifest_asset.contains("\"route_contracts\""));

        let boundary_asset =
            hala_simulate_blockdiagram_frozen_asset("foundation_boundary").unwrap();
        assert!(boundary_asset.contains("\"public_mainline\""));
        assert!(boundary_asset.contains("\"internal_validation\""));

        let descriptor = hala_simulate_blockdiagram_frozen_asset_descriptor(
            HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_FILE_ASSET,
        )
        .unwrap();
        assert_eq!(descriptor.asset_id, "foundation_boundary");
        assert_eq!(descriptor.template_id, None);
        assert_eq!(
            descriptor.commitment,
            HalaSimulateBlockDiagramCommitmentLevel::PublicMainline
        );
        assert_eq!(
            descriptor.file_name,
            HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_BOUNDARY_ASSET
        );
        assert_eq!(
            hala_simulate_blockdiagram_frozen_asset(
                "freeze-stage/blockdiagram_foundation_boundary.json"
            )
            .unwrap(),
            boundary_asset
        );
        let minified_boundary = minify_json_text(boundary_asset);
        let boundary_from_text =
            hala_simulate_blockdiagram_frozen_asset_descriptor_from_text(&minified_boundary)
                .unwrap();
        assert_eq!(boundary_from_text.asset_id, "foundation_boundary");
        assert!(hala_simulate_blockdiagram_frozen_asset("missing_asset").is_none());
    }

    #[test]
    fn test_blockdiagram_foundation_json_helpers_match_registry_assets() {
        assert_eq!(
            hala_simulate_blockdiagram_foundation_freeze_json(),
            hala_simulate_blockdiagram_frozen_asset("foundation_freeze").unwrap()
        );
        assert_eq!(
            hala_simulate_blockdiagram_foundation_packet_json(),
            hala_simulate_blockdiagram_frozen_asset("foundation_packet").unwrap()
        );
        assert_eq!(
            hala_simulate_blockdiagram_foundation_boundary_json(),
            hala_simulate_blockdiagram_frozen_asset("foundation_boundary").unwrap()
        );
        assert_eq!(
            hala_simulate_blockdiagram_foundation_manifest_json(),
            hala_simulate_blockdiagram_frozen_asset("foundation_manifest").unwrap()
        );
        assert_eq!(
            hala_simulate_blockdiagram_foundation_workspace_entry_json(),
            hala_simulate_blockdiagram_frozen_asset("foundation_workspace_entry").unwrap()
        );
        assert_eq!(
            hala_simulate_blockdiagram_acceptance_evaluation_json(),
            hala_simulate_blockdiagram_frozen_asset("acceptance_evaluation").unwrap()
        );
    }

    #[test]
    fn test_blockdiagram_foundation_surface_packet_lists_restore_loaders() {
        let expected_restore_operations = [
            "\"hala_blockdiagram_load_foundation_freeze\"",
            "\"hala_blockdiagram_load_foundation_packet\"",
            "\"hala_blockdiagram_load_foundation_boundary\"",
            "\"hala_blockdiagram_load_foundation_workspace_entry\"",
            "\"hala_blockdiagram_load_acceptance_evaluation\"",
            "\"hala_blockdiagram_load_package\"",
            "\"hala_blockdiagram_load_block_diagram\"",
            "\"hala_blockdiagram_load_formal_object\"",
        ];

        for operation in expected_restore_operations {
            assert!(hala_simulate_blockdiagram_foundation_packet_json().contains(operation));
            assert!(
                hala_simulate_blockdiagram_foundation_workspace_entry_json().contains(operation)
            );
            assert!(hala_simulate_blockdiagram_foundation_manifest_json().contains(operation));
        }
    }

    #[test]
    fn test_blockdiagram_sample_lookup_supports_aliases() {
        assert_eq!(
            hala_simulate_blockdiagram_sample_names(),
            &HALA_SIMULATE_BLOCKDIAGRAM_SAMPLE_NAMES
        );

        let teaching_descriptor =
            hala_simulate_blockdiagram_sample_descriptor("blockdiagram_teaching_sample").unwrap();
        assert_eq!(teaching_descriptor.asset_id, "teaching_sample");
        assert_eq!(
            teaching_descriptor.template_id,
            Some("blockdiagram_teaching_sample")
        );
        assert_eq!(
            teaching_descriptor.commitment,
            HalaSimulateBlockDiagramCommitmentLevel::PublicMainline
        );
        assert_eq!(
            teaching_descriptor.file_name,
            HALA_SIMULATE_BLOCKDIAGRAM_TEACHING_SAMPLE_ASSET
        );

        let teaching_json =
            hala_simulate_blockdiagram_sample("blockdiagram_teaching_sample.json").unwrap();
        assert!(teaching_json.contains("\"object_id\": \"BlockDiagramTeachingSample_object\""));
        assert!(teaching_json.contains("\"display_name\": \"BlockDiagramTeachingSample\""));
        let minified_teaching = minify_json_text(teaching_json);
        let teaching_from_text =
            hala_simulate_blockdiagram_sample_descriptor_from_text(&minified_teaching).unwrap();
        assert_eq!(teaching_from_text.asset_id, "teaching_sample");

        let research_json = hala_simulate_blockdiagram_sample(
            HALA_SIMULATE_BLOCKDIAGRAM_RESEARCH_SAMPLE_FILE_ASSET,
        )
        .unwrap();
        assert!(research_json.contains("\"object_id\": \"MultiDomainResearchReproSample_object\""));
        assert!(research_json.contains("\"display_name\": \"MultiDomainResearchReproSample\""));

        let hardware_json =
            hala_simulate_blockdiagram_sample("blockdiagram_hardware_promotion_evaluation")
                .unwrap();
        let hardware_descriptor = hala_simulate_blockdiagram_sample_descriptor(
            "blockdiagram_hardware_promotion_evaluation",
        )
        .unwrap();
        assert_eq!(
            hardware_descriptor.commitment,
            HalaSimulateBlockDiagramCommitmentLevel::InternalValidation
        );
        assert!(hardware_json
            .contains("\"object_id\": \"BlockDiagramHardwarePromotionEvaluation_object\""));
        assert!(
            hardware_json.contains("\"display_name\": \"BlockDiagramHardwarePromotionEvaluation\"")
        );

        assert!(hala_simulate_blockdiagram_sample("foundation_packet").is_none());
        assert!(hala_simulate_blockdiagram_sample_descriptor("missing_sample").is_none());
    }

    #[test]
    fn test_blockdiagram_public_and_internal_sample_views_freeze_commitment_boundaries() {
        assert_eq!(
            hala_simulate_blockdiagram_public_sample_names(),
            &HALA_SIMULATE_BLOCKDIAGRAM_PUBLIC_SAMPLE_NAMES
        );
        assert_eq!(
            hala_simulate_blockdiagram_internal_validation_sample_names(),
            &HALA_SIMULATE_BLOCKDIAGRAM_INTERNAL_VALIDATION_SAMPLE_NAMES
        );
        assert_eq!(
            hala_simulate_blockdiagram_public_sample_descriptors(),
            &HALA_SIMULATE_BLOCKDIAGRAM_PUBLIC_SAMPLE_DESCRIPTORS
        );
        assert_eq!(
            hala_simulate_blockdiagram_internal_validation_sample_descriptors(),
            &HALA_SIMULATE_BLOCKDIAGRAM_INTERNAL_VALIDATION_SAMPLE_DESCRIPTORS
        );

        assert_eq!(
            hala_simulate_blockdiagram_public_sample_descriptor("blockdiagram_teaching_sample")
                .unwrap()
                .asset_id,
            "teaching_sample"
        );
        assert_eq!(
            hala_simulate_blockdiagram_public_sample_descriptor("research_sample")
                .unwrap()
                .commitment,
            HalaSimulateBlockDiagramCommitmentLevel::PublicMainline
        );
        assert!(
            hala_simulate_blockdiagram_public_sample("hardware_promotion_evaluation").is_none()
        );
        assert!(
            hala_simulate_blockdiagram_public_sample_descriptor(
                "blockdiagram_hardware_promotion_evaluation"
            )
            .is_none()
        );

        let public_teaching =
            hala_simulate_blockdiagram_public_sample("blockdiagram_teaching_sample").unwrap();
        let public_teaching_minified = minify_json_text(public_teaching);
        assert_eq!(
            hala_simulate_blockdiagram_public_sample_descriptor_from_text(
                &public_teaching_minified
            )
            .unwrap()
            .asset_id,
            "teaching_sample"
        );
        assert!(
            hala_simulate_blockdiagram_internal_validation_sample_descriptor_from_text(
                &public_teaching_minified
            )
            .is_none()
        );

        let internal_hardware = hala_simulate_blockdiagram_internal_validation_sample(
            "blockdiagram_hardware_promotion_evaluation",
        )
        .unwrap();
        let internal_hardware_minified = minify_json_text(internal_hardware);
        assert_eq!(
            hala_simulate_blockdiagram_internal_validation_sample_descriptor(
                "hardware_promotion_evaluation"
            )
            .unwrap()
            .commitment,
            HalaSimulateBlockDiagramCommitmentLevel::InternalValidation
        );
        assert_eq!(
            hala_simulate_blockdiagram_internal_validation_sample_descriptor_from_text(
                &internal_hardware_minified
            )
            .unwrap()
            .asset_id,
            "hardware_promotion_evaluation"
        );
        assert!(
            hala_simulate_blockdiagram_internal_validation_sample("research_sample").is_none()
        );
        assert!(
            hala_simulate_blockdiagram_public_sample_descriptor_from_text(
                &internal_hardware_minified
            )
            .is_none()
        );
    }

    #[test]
    fn test_brownian() {
        let p = brownian_motion(100, 0.01, 42);
        assert_eq!(p.len(), 101);
        assert_eq!(p[0], 0.0);
    }

    #[test]
    fn test_mc_volume() {
        let (val, _) = mc_integrate(|_| 1.0, &[(0.0, 1.0), (0.0, 1.0)], 10000, 42);
        assert!((val - 1.0).abs() < 0.1);
    }

    #[test]
    fn test_blockdiagram_freeze_asset_materialization() {
        let temp_root = std::env::temp_dir().join(format!(
            "hala_simulate_blockdiagram_assets_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));

        let written =
            hala_simulate_write_blockdiagram_freeze_stage_assets(Some(temp_root.as_path()))
                .unwrap();

        assert_eq!(
            written.len(),
            HALA_SIMULATE_BLOCKDIAGRAM_FROZEN_ASSET_DESCRIPTORS.len()
        );
        for path in &written {
            assert!(
                path.exists(),
                "expected materialized simulate asset at {:?}",
                path
            );
        }

        let packet_path = temp_root
            .join("rsrc")
            .join("hala-simulate")
            .join("freeze-stage")
            .join(HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_PACKET_ASSET);
        let workspace_entry_path = temp_root
            .join("rsrc")
            .join("hala-simulate")
            .join("freeze-stage")
            .join(HALA_SIMULATE_BLOCKDIAGRAM_FOUNDATION_WORKSPACE_ENTRY_ASSET);
        assert!(packet_path.exists());
        assert!(workspace_entry_path.exists());

        let packet_json = fs::read_to_string(&packet_path).unwrap();
        assert!(packet_json.contains("\"native_self_check\""));
        assert!(packet_json.contains("\"blockdiagram_acceptance_suite\""));

        let workspace_json = fs::read_to_string(&workspace_entry_path).unwrap();
        assert!(workspace_json.contains("\"entry_id\""));
        assert!(workspace_json.contains("\"route_contracts\""));

        let _ = fs::remove_dir_all(temp_root);
    }
}
