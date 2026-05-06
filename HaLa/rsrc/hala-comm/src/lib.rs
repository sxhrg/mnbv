//! HaLa Communications - modulation, coding, channel models, and Topic 18 link simulation.

use std::collections::{BTreeMap, BTreeSet};
use std::error::Error;
use std::f64::consts::PI;
use std::fmt::{self, Write};

pub const HALA_COMM_LINK_VERSION_TAG: &str = "comm.link.v1";

const DEFAULT_PREVIEW_BITS: usize = 64;
const DEFAULT_PREVIEW_SYMBOLS: usize = 16;
const DEFAULT_TRELLIS_CONSTRAINT_LENGTH: usize = 3;
const DEFAULT_TRELLIS_GENERATORS: [u32; 2] = [7, 5];
const DEFAULT_POLAR_CODEWORD_LENGTH: usize = 16;
const DEFAULT_POLAR_INFO_LENGTH: usize = 8;
const DEFAULT_POLAR_LIST_SIZE: usize = 8;

#[derive(Clone, Debug, PartialEq)]
pub enum LinkValue {
    Bool(bool),
    Integer(i64),
    Unsigned(u64),
    Float(f64),
    String(String),
    List(Vec<LinkValue>),
    Map(BTreeMap<String, LinkValue>),
}

pub type LinkDict = BTreeMap<String, LinkValue>;

impl LinkValue {
    pub fn as_bool(&self) -> Option<bool> {
        match self {
            Self::Bool(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_i64(&self) -> Option<i64> {
        match self {
            Self::Integer(value) => Some(*value),
            Self::Unsigned(value) => i64::try_from(*value).ok(),
            _ => None,
        }
    }

    pub fn as_u64(&self) -> Option<u64> {
        match self {
            Self::Integer(value) => u64::try_from(*value).ok(),
            Self::Unsigned(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_f64(&self) -> Option<f64> {
        match self {
            Self::Integer(value) => Some(*value as f64),
            Self::Unsigned(value) => Some(*value as f64),
            Self::Float(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_str(&self) -> Option<&str> {
        match self {
            Self::String(value) => Some(value.as_str()),
            _ => None,
        }
    }

    pub fn as_list(&self) -> Option<&[LinkValue]> {
        match self {
            Self::List(value) => Some(value.as_slice()),
            _ => None,
        }
    }

    pub fn as_map(&self) -> Option<&LinkDict> {
        match self {
            Self::Map(value) => Some(value),
            _ => None,
        }
    }
}

impl From<bool> for LinkValue {
    fn from(value: bool) -> Self {
        Self::Bool(value)
    }
}

impl From<i64> for LinkValue {
    fn from(value: i64) -> Self {
        Self::Integer(value)
    }
}

impl From<u64> for LinkValue {
    fn from(value: u64) -> Self {
        Self::Unsigned(value)
    }
}

impl From<f64> for LinkValue {
    fn from(value: f64) -> Self {
        Self::Float(value)
    }
}

impl From<String> for LinkValue {
    fn from(value: String) -> Self {
        Self::String(value)
    }
}

impl From<&str> for LinkValue {
    fn from(value: &str) -> Self {
        Self::String(value.to_string())
    }
}

impl From<Vec<LinkValue>> for LinkValue {
    fn from(value: Vec<LinkValue>) -> Self {
        Self::List(value)
    }
}

impl From<LinkDict> for LinkValue {
    fn from(value: LinkDict) -> Self {
        Self::Map(value)
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct LinkWorkspaceRecord {
    pub artifact_family: &'static str,
    pub artifact_kind: &'static str,
    pub version_tag: &'static str,
    pub payload: LinkDict,
}

impl LinkWorkspaceRecord {
    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert("artifact_family".to_string(), self.artifact_family.into());
        payload.insert("artifact_kind".to_string(), self.artifact_kind.into());
        payload.insert("version_tag".to_string(), self.version_tag.into());
        payload.insert("payload".to_string(), self.payload.clone().into());
        payload
    }
}

fn workspace_record(kind: &'static str, payload: LinkDict) -> LinkWorkspaceRecord {
    LinkWorkspaceRecord {
        artifact_family: "comm",
        artifact_kind: kind,
        version_tag: HALA_COMM_LINK_VERSION_TAG,
        payload,
    }
}

fn unsigned_value(value: usize) -> LinkValue {
    LinkValue::Unsigned(value as u64)
}

fn unsigned_u32_value(value: u32) -> LinkValue {
    LinkValue::Unsigned(value as u64)
}

fn list_of_u8(values: &[u8]) -> LinkValue {
    LinkValue::List(
        values
            .iter()
            .map(|&value| LinkValue::Unsigned(value as u64))
            .collect(),
    )
}

fn list_of_u32(values: &[u32]) -> LinkValue {
    LinkValue::List(
        values
            .iter()
            .map(|&value| unsigned_u32_value(value))
            .collect(),
    )
}

fn list_of_f64(values: &[f64]) -> LinkValue {
    LinkValue::List(values.iter().copied().map(LinkValue::Float).collect())
}

fn is_power_of_two(value: usize) -> bool {
    value != 0 && (value & (value - 1)) == 0
}

fn integer_sqrt(value: usize) -> usize {
    if value <= 1 {
        return value;
    }

    let mut root = 1usize;
    while (root + 1).saturating_mul(root + 1) <= value {
        root += 1;
    }
    root
}

fn integer_log2(value: usize) -> usize {
    let mut result = 0usize;
    let mut current = value;
    while current > 1 {
        current >>= 1;
        result += 1;
    }
    result
}

fn hamming_block_lengths(r: usize) -> Option<(usize, usize)> {
    let n = (1usize).checked_shl(r as u32)?.checked_sub(1)?;
    let k = n.checked_sub(r)?;
    Some((n, k))
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
struct ComplexSample {
    re: f64,
    im: f64,
}

impl ComplexSample {
    fn new(re: f64, im: f64) -> Self {
        Self { re, im }
    }

    fn magnitude(self) -> f64 {
        self.magnitude_sq().sqrt()
    }

    fn magnitude_sq(self) -> f64 {
        self.re * self.re + self.im * self.im
    }

    fn add(self, rhs: Self) -> Self {
        Self::new(self.re + rhs.re, self.im + rhs.im)
    }

    fn mul(self, rhs: Self) -> Self {
        Self::new(
            self.re * rhs.re - self.im * rhs.im,
            self.re * rhs.im + self.im * rhs.re,
        )
    }

    fn div(self, rhs: Self) -> Self {
        let denom = rhs.magnitude_sq();
        Self::new(
            (self.re * rhs.re + self.im * rhs.im) / denom,
            (self.im * rhs.re - self.re * rhs.im) / denom,
        )
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LinkModulation {
    Bpsk,
    Qpsk,
    Psk,
    Qam16,
    Qam,
}

impl LinkModulation {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::Bpsk => "bpsk",
            Self::Qpsk => "qpsk",
            Self::Psk => "psk",
            Self::Qam16 => "qam16",
            Self::Qam => "qam",
        }
    }

    fn schema_name(self) -> &'static str {
        match self {
            Self::Bpsk => "bpsk",
            Self::Qpsk => "qpsk",
            Self::Psk => "psk",
            Self::Qam16 | Self::Qam => "qam",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LinkChannelModel {
    Awgn,
    Rayleigh,
    Rician,
}

impl LinkChannelModel {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::Awgn => "awgn",
            Self::Rayleigh => "rayleigh",
            Self::Rician => "rician",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LinkCodingScheme {
    None,
    Hamming74,
    Hamming,
    Repetition,
    Convolutional,
    Polar,
}

impl LinkCodingScheme {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::None => "none",
            Self::Hamming74 => "hamming74",
            Self::Hamming => "hamming",
            Self::Repetition => "repetition",
            Self::Convolutional => "conv",
            Self::Polar => "polar",
        }
    }

    pub fn code_rate(self) -> f64 {
        match self {
            Self::None => 1.0,
            Self::Hamming74 => 4.0 / 7.0,
            Self::Hamming => f64::NAN,
            // Repetition and convolutional rates depend on scenario-specific parameters.
            Self::Repetition | Self::Convolutional | Self::Polar => f64::NAN,
        }
    }

    fn schema_name(self) -> &'static str {
        match self {
            Self::None => "none",
            Self::Hamming74 | Self::Hamming => "hamming",
            Self::Repetition => "repetition",
            Self::Convolutional => "conv",
            Self::Polar => "polar",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LinkPolarDecoder {
    Sc,
    Scl,
}

impl LinkPolarDecoder {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::Sc => "sc",
            Self::Scl => "scl",
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum LinkSimulationError {
    InvalidConfig(&'static str),
    DuplicateScenario(String),
    UnknownScenario(String),
    EmptyBits,
    InvalidBit { index: usize, value: u8 },
}

impl fmt::Display for LinkSimulationError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::InvalidConfig(message) => write!(f, "invalid link simulation config: {message}"),
            Self::DuplicateScenario(name) => write!(f, "duplicate scenario in table: {name}"),
            Self::UnknownScenario(name) => write!(f, "unknown communication link scenario: {name}"),
            Self::EmptyBits => write!(f, "bit payload must not be empty"),
            Self::InvalidBit { index, value } => {
                write!(
                    f,
                    "bit payload must contain only 0 or 1 values (index {index}, value {value})"
                )
            }
        }
    }
}

impl Error for LinkSimulationError {}

#[derive(Clone, Debug, PartialEq)]
pub struct CommunicationLinkScenarioConfig {
    pub scenario_name: String,
    pub modulation: LinkModulation,
    pub channel_model: LinkChannelModel,
    pub coding_scheme: LinkCodingScheme,
    pub snr_db: f64,
    pub num_bits: usize,
    pub frame_size: usize,
    pub random_seed: u64,
    pub qam_order: usize,
    pub psk_order: usize,
    pub hamming_r: usize,
    pub polar_codeword_length: usize,
    pub polar_info_length: usize,
    pub polar_decoder: LinkPolarDecoder,
    pub polar_list_size: usize,
    pub repetition_factor: usize,
    pub trellis_constraint_length: usize,
    pub trellis_generators: Vec<u32>,
    pub rician_k_factor: f64,
    pub path_loss_db: f64,
    pub replay_preview_bits: usize,
    pub replay_preview_symbols: usize,
}

impl CommunicationLinkScenarioConfig {
    pub fn validate(&self) -> Result<(), LinkSimulationError> {
        if self.scenario_name.trim().is_empty() {
            return Err(LinkSimulationError::InvalidConfig(
                "scenario_name must not be empty",
            ));
        }
        if self.num_bits == 0 {
            return Err(LinkSimulationError::InvalidConfig(
                "num_bits must be positive",
            ));
        }
        if self.frame_size == 0 {
            return Err(LinkSimulationError::InvalidConfig(
                "frame_size must be positive",
            ));
        }
        if !(self.snr_db.is_finite()
            || (self.snr_db.is_infinite() && self.snr_db.is_sign_positive()))
        {
            return Err(LinkSimulationError::InvalidConfig(
                "snr_db must be finite or +inf",
            ));
        }
        if !self.path_loss_db.is_finite() || self.path_loss_db < 0.0 {
            return Err(LinkSimulationError::InvalidConfig(
                "path_loss_db must be a finite non-negative value",
            ));
        }
        if !self.rician_k_factor.is_finite() || self.rician_k_factor < 0.0 {
            return Err(LinkSimulationError::InvalidConfig(
                "rician_k_factor must be a finite non-negative value",
            ));
        }
        if self.coding_scheme == LinkCodingScheme::Repetition
            && (self.repetition_factor == 0 || self.repetition_factor % 2 == 0)
        {
            return Err(LinkSimulationError::InvalidConfig(
                "repetition_factor must be a positive odd integer",
            ));
        }
        if self.coding_scheme == LinkCodingScheme::Convolutional {
            validate_convolutional_trellis(
                self.trellis_constraint_length,
                &self.trellis_generators,
            )?;
        }
        if self.replay_preview_bits == 0 || self.replay_preview_symbols == 0 {
            return Err(LinkSimulationError::InvalidConfig(
                "preview lengths must be positive",
            ));
        }
        match self.modulation {
            LinkModulation::Psk => {
                if self.psk_order < 2 || !is_power_of_two(self.psk_order) {
                    return Err(LinkSimulationError::InvalidConfig(
                        "psk_order must be a power of two >= 2",
                    ));
                }
            }
            LinkModulation::Qam => {
                let side = integer_sqrt(self.qam_order);
                if self.qam_order < 4
                    || side * side != self.qam_order
                    || !is_power_of_two(self.qam_order)
                {
                    return Err(LinkSimulationError::InvalidConfig(
                        "qam_order must be a square power of two, such as 16 or 64",
                    ));
                }
            }
            LinkModulation::Qam16 => {
                if self.qam_order != 16 {
                    return Err(LinkSimulationError::InvalidConfig(
                        "qam_order must be 16 when modulation is Qam16",
                    ));
                }
            }
            LinkModulation::Bpsk | LinkModulation::Qpsk => {}
        }
        match self.coding_scheme {
            LinkCodingScheme::Hamming => {
                if self.hamming_r < 2 {
                    return Err(LinkSimulationError::InvalidConfig(
                        "hamming_r must be at least 2",
                    ));
                }
                let Some((n, k)) = hamming_block_lengths(self.hamming_r) else {
                    return Err(LinkSimulationError::InvalidConfig(
                        "hamming_r is too large for the target platform",
                    ));
                };
                if k == 0 || n <= self.hamming_r {
                    return Err(LinkSimulationError::InvalidConfig(
                        "hamming_r must describe a valid Hamming code with r >= 2",
                    ));
                }
            }
            LinkCodingScheme::Hamming74 => {
                if self.hamming_r != 3 {
                    return Err(LinkSimulationError::InvalidConfig(
                        "hamming_r must be 3 when coding_scheme is Hamming74",
                    ));
                }
            }
            LinkCodingScheme::Polar => {
                if self.polar_codeword_length < 2 || !is_power_of_two(self.polar_codeword_length) {
                    return Err(LinkSimulationError::InvalidConfig(
                        "polar_codeword_length must be a power of two >= 2",
                    ));
                }
                if self.polar_info_length == 0
                    || self.polar_info_length > self.polar_codeword_length
                {
                    return Err(LinkSimulationError::InvalidConfig(
                        "polar_info_length must satisfy 0 < polar_info_length <= polar_codeword_length",
                    ));
                }
                if self.polar_list_size == 0 {
                    return Err(LinkSimulationError::InvalidConfig(
                        "polar_list_size must be positive",
                    ));
                }
            }
            LinkCodingScheme::None
            | LinkCodingScheme::Repetition
            | LinkCodingScheme::Convolutional => {}
        }
        Ok(())
    }

    pub fn bits_per_symbol(&self) -> usize {
        match self.modulation {
            LinkModulation::Bpsk => 1,
            LinkModulation::Qpsk => 2,
            LinkModulation::Psk => integer_log2(self.psk_order.max(1)),
            LinkModulation::Qam16 => 4,
            LinkModulation::Qam => integer_log2(self.qam_order.max(1)),
        }
    }

    pub fn code_rate(&self) -> f64 {
        match self.coding_scheme {
            LinkCodingScheme::Hamming => {
                let Some((n, k)) = hamming_block_lengths(self.hamming_r) else {
                    return f64::NAN;
                };
                k as f64 / n as f64
            }
            LinkCodingScheme::Repetition => {
                if self.repetition_factor == 0 {
                    f64::NAN
                } else {
                    1.0 / self.repetition_factor as f64
                }
            }
            LinkCodingScheme::Convolutional => {
                if self.trellis_generators.is_empty() {
                    f64::NAN
                } else {
                    1.0 / self.trellis_generators.len() as f64
                }
            }
            LinkCodingScheme::Polar => {
                self.polar_info_length as f64 / self.polar_codeword_length as f64
            }
            _ => self.coding_scheme.code_rate(),
        }
    }

    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert(
            "scenario_name".to_string(),
            self.scenario_name.clone().into(),
        );
        payload.insert(
            "modulation".to_string(),
            self.modulation.schema_name().into(),
        );
        payload.insert(
            "channel_model".to_string(),
            self.channel_model.as_str().into(),
        );
        payload.insert(
            "coding_scheme".to_string(),
            self.coding_scheme.schema_name().into(),
        );
        payload.insert("snr_db".to_string(), self.snr_db.into());
        payload.insert("num_bits".to_string(), unsigned_value(self.num_bits));
        payload.insert("frame_size".to_string(), unsigned_value(self.frame_size));
        payload.insert("random_seed".to_string(), self.random_seed.into());
        payload.insert("qam_order".to_string(), unsigned_value(self.qam_order));
        payload.insert("psk_order".to_string(), unsigned_value(self.psk_order));
        payload.insert("hamming_r".to_string(), unsigned_value(self.hamming_r));
        if self.coding_scheme == LinkCodingScheme::Polar {
            payload.insert(
                "polar_codeword_length".to_string(),
                unsigned_value(self.polar_codeword_length),
            );
            payload.insert(
                "polar_info_length".to_string(),
                unsigned_value(self.polar_info_length),
            );
            payload.insert(
                "polar_decoder".to_string(),
                self.polar_decoder.as_str().into(),
            );
            payload.insert(
                "polar_list_size".to_string(),
                unsigned_value(self.polar_list_size),
            );
        }
        payload.insert(
            "repetition_factor".to_string(),
            unsigned_value(self.repetition_factor),
        );
        payload.insert(
            "trellis_constraint_length".to_string(),
            unsigned_value(self.trellis_constraint_length),
        );
        payload.insert(
            "trellis_generators".to_string(),
            list_of_u32(&self.trellis_generators),
        );
        payload.insert("rician_k_factor".to_string(), self.rician_k_factor.into());
        payload.insert("path_loss_db".to_string(), self.path_loss_db.into());
        payload.insert(
            "replay_preview_bits".to_string(),
            unsigned_value(self.replay_preview_bits),
        );
        payload.insert(
            "replay_preview_symbols".to_string(),
            unsigned_value(self.replay_preview_symbols),
        );
        payload.insert(
            "bits_per_symbol".to_string(),
            unsigned_value(self.bits_per_symbol()),
        );
        payload.insert("code_rate".to_string(), self.code_rate().into());
        payload
    }

    pub fn to_workspace_record(&self) -> LinkWorkspaceRecord {
        workspace_record("link_scenario_config", self.to_dict())
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct CommunicationLinkScenarioConfigTable {
    pub scenarios: Vec<CommunicationLinkScenarioConfig>,
    pub table_id: String,
    pub version_tag: &'static str,
}

impl CommunicationLinkScenarioConfigTable {
    pub fn new(
        scenarios: Vec<CommunicationLinkScenarioConfig>,
    ) -> Result<Self, LinkSimulationError> {
        if scenarios.is_empty() {
            return Err(LinkSimulationError::InvalidConfig(
                "scenario table must contain at least one scenario",
            ));
        }

        let scenarios: Vec<CommunicationLinkScenarioConfig> = scenarios
            .into_iter()
            .map(|mut scenario| {
                scenario.scenario_name = scenario.scenario_name.trim().to_string();
                scenario
            })
            .collect();

        let mut seen: Vec<&str> = Vec::new();
        for scenario in &scenarios {
            scenario.validate()?;
            let name = scenario.scenario_name.trim();
            if seen.iter().any(|candidate| *candidate == name) {
                return Err(LinkSimulationError::DuplicateScenario(name.to_string()));
            }
            seen.push(name);
        }

        Ok(Self {
            scenarios,
            table_id: "comm.link.scenario-table.default".to_string(),
            version_tag: HALA_COMM_LINK_VERSION_TAG,
        })
    }

    pub fn get(
        &self,
        scenario_name: &str,
    ) -> Result<&CommunicationLinkScenarioConfig, LinkSimulationError> {
        let key = scenario_name.trim();
        self.scenarios
            .iter()
            .find(|scenario| scenario.scenario_name.trim() == key)
            .ok_or_else(|| LinkSimulationError::UnknownScenario(key.to_string()))
    }

    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert(
            "scenarios".to_string(),
            LinkValue::List(
                self.scenarios
                    .iter()
                    .map(|scenario| scenario.to_dict().into())
                    .collect(),
            ),
        );
        payload.insert("table_id".to_string(), self.table_id.clone().into());
        payload.insert("version_tag".to_string(), self.version_tag.into());
        payload
    }

    pub fn to_workspace_record(&self) -> LinkWorkspaceRecord {
        workspace_record("link_scenario_config_table", self.to_dict())
    }

    pub fn run(
        &self,
        bits_by_scenario: Option<&BTreeMap<String, Vec<u8>>>,
        seed_overrides: Option<&BTreeMap<String, u64>>,
    ) -> Result<CommunicationLinkScenarioRunCollection, LinkSimulationError> {
        if let Some(values) = bits_by_scenario {
            for scenario_name in values.keys() {
                self.get(scenario_name)?;
            }
        }
        if let Some(values) = seed_overrides {
            for scenario_name in values.keys() {
                self.get(scenario_name)?;
            }
        }

        let mut run_results = Vec::with_capacity(self.scenarios.len());
        for scenario in &self.scenarios {
            let bits = bits_by_scenario
                .and_then(|values| lookup_scenario_value(&scenario.scenario_name, values))
                .map(Vec::as_slice);
            let seed = seed_overrides
                .and_then(|values| lookup_scenario_value(&scenario.scenario_name, values))
                .copied();
            run_results.push(simulate_link(scenario, bits, seed)?);
        }

        CommunicationLinkScenarioRunCollection::new(self.table_id.clone(), run_results)
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct CommunicationLinkBitErrorStatisticsArchive {
    pub simulation_id: String,
    pub scenario_name: String,
    pub modulation: LinkModulation,
    pub channel_model: LinkChannelModel,
    pub coding_scheme: LinkCodingScheme,
    pub requested_snr_db: f64,
    pub compared_bits: usize,
    pub bit_errors: usize,
    pub frame_count: usize,
    pub frame_errors: usize,
    pub total_source_bits: usize,
    pub total_encoded_bits: usize,
    pub total_symbols: usize,
    pub bits_per_symbol: usize,
    pub code_rate: f64,
    pub measured_snr_db: f64,
    pub average_evm_percent: f64,
    pub average_channel_gain: f64,
    pub signal_power: f64,
    pub noise_power: f64,
    pub version_tag: &'static str,
}

impl CommunicationLinkBitErrorStatisticsArchive {
    pub fn ber(&self) -> f64 {
        if self.compared_bits == 0 {
            0.0
        } else {
            self.bit_errors as f64 / self.compared_bits as f64
        }
    }

    pub fn fer(&self) -> f64 {
        if self.frame_count == 0 {
            0.0
        } else {
            self.frame_errors as f64 / self.frame_count as f64
        }
    }

    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert(
            "simulation_id".to_string(),
            self.simulation_id.clone().into(),
        );
        payload.insert(
            "scenario_name".to_string(),
            self.scenario_name.clone().into(),
        );
        payload.insert(
            "modulation".to_string(),
            self.modulation.schema_name().into(),
        );
        payload.insert(
            "channel_model".to_string(),
            self.channel_model.as_str().into(),
        );
        payload.insert(
            "coding_scheme".to_string(),
            self.coding_scheme.schema_name().into(),
        );
        payload.insert("requested_snr_db".to_string(), self.requested_snr_db.into());
        payload.insert(
            "compared_bits".to_string(),
            unsigned_value(self.compared_bits),
        );
        payload.insert("bit_errors".to_string(), unsigned_value(self.bit_errors));
        payload.insert("frame_count".to_string(), unsigned_value(self.frame_count));
        payload.insert(
            "frame_errors".to_string(),
            unsigned_value(self.frame_errors),
        );
        payload.insert(
            "total_source_bits".to_string(),
            unsigned_value(self.total_source_bits),
        );
        payload.insert(
            "total_encoded_bits".to_string(),
            unsigned_value(self.total_encoded_bits),
        );
        payload.insert(
            "total_symbols".to_string(),
            unsigned_value(self.total_symbols),
        );
        payload.insert(
            "bits_per_symbol".to_string(),
            unsigned_value(self.bits_per_symbol),
        );
        payload.insert("code_rate".to_string(), self.code_rate.into());
        payload.insert("measured_snr_db".to_string(), self.measured_snr_db.into());
        payload.insert(
            "average_evm_percent".to_string(),
            self.average_evm_percent.into(),
        );
        payload.insert(
            "average_channel_gain".to_string(),
            self.average_channel_gain.into(),
        );
        payload.insert("signal_power".to_string(), self.signal_power.into());
        payload.insert("noise_power".to_string(), self.noise_power.into());
        payload.insert("version_tag".to_string(), self.version_tag.into());
        payload.insert("ber".to_string(), self.ber().into());
        payload.insert("fer".to_string(), self.fer().into());
        payload
    }

    pub fn to_workspace_record(&self) -> LinkWorkspaceRecord {
        workspace_record("bit_error_statistics_archive", self.to_dict())
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct CommunicationLinkReplayRecord {
    pub simulation_id: String,
    pub scenario_name: String,
    pub record_id: String,
    pub random_seed: u64,
    pub frame_index: usize,
    pub source_bit_count: usize,
    pub encoded_bit_count: usize,
    pub symbol_count: usize,
    pub coding_pad_bits: usize,
    pub modulation_pad_bits: usize,
    pub tx_bits_preview: Vec<u8>,
    pub encoded_bits_preview: Vec<u8>,
    pub decoded_bits_preview: Vec<u8>,
    pub channel_coeff_real_preview: Vec<f64>,
    pub channel_coeff_imag_preview: Vec<f64>,
    pub tx_symbol_real_preview: Vec<f64>,
    pub tx_symbol_imag_preview: Vec<f64>,
    pub rx_symbol_real_preview: Vec<f64>,
    pub rx_symbol_imag_preview: Vec<f64>,
    pub equalized_symbol_real_preview: Vec<f64>,
    pub equalized_symbol_imag_preview: Vec<f64>,
    pub version_tag: &'static str,
}

impl CommunicationLinkReplayRecord {
    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert(
            "simulation_id".to_string(),
            self.simulation_id.clone().into(),
        );
        payload.insert(
            "scenario_name".to_string(),
            self.scenario_name.clone().into(),
        );
        payload.insert("record_id".to_string(), self.record_id.clone().into());
        payload.insert("random_seed".to_string(), self.random_seed.into());
        payload.insert("frame_index".to_string(), unsigned_value(self.frame_index));
        payload.insert(
            "source_bit_count".to_string(),
            unsigned_value(self.source_bit_count),
        );
        payload.insert(
            "encoded_bit_count".to_string(),
            unsigned_value(self.encoded_bit_count),
        );
        payload.insert(
            "symbol_count".to_string(),
            unsigned_value(self.symbol_count),
        );
        payload.insert(
            "coding_pad_bits".to_string(),
            unsigned_value(self.coding_pad_bits),
        );
        payload.insert(
            "modulation_pad_bits".to_string(),
            unsigned_value(self.modulation_pad_bits),
        );
        payload.insert(
            "tx_bits_preview".to_string(),
            list_of_u8(&self.tx_bits_preview),
        );
        payload.insert(
            "encoded_bits_preview".to_string(),
            list_of_u8(&self.encoded_bits_preview),
        );
        payload.insert(
            "decoded_bits_preview".to_string(),
            list_of_u8(&self.decoded_bits_preview),
        );
        payload.insert(
            "channel_coeff_real_preview".to_string(),
            list_of_f64(&self.channel_coeff_real_preview),
        );
        payload.insert(
            "channel_coeff_imag_preview".to_string(),
            list_of_f64(&self.channel_coeff_imag_preview),
        );
        payload.insert(
            "tx_symbol_real_preview".to_string(),
            list_of_f64(&self.tx_symbol_real_preview),
        );
        payload.insert(
            "tx_symbol_imag_preview".to_string(),
            list_of_f64(&self.tx_symbol_imag_preview),
        );
        payload.insert(
            "rx_symbol_real_preview".to_string(),
            list_of_f64(&self.rx_symbol_real_preview),
        );
        payload.insert(
            "rx_symbol_imag_preview".to_string(),
            list_of_f64(&self.rx_symbol_imag_preview),
        );
        payload.insert(
            "equalized_symbol_real_preview".to_string(),
            list_of_f64(&self.equalized_symbol_real_preview),
        );
        payload.insert(
            "equalized_symbol_imag_preview".to_string(),
            list_of_f64(&self.equalized_symbol_imag_preview),
        );
        payload.insert("version_tag".to_string(), self.version_tag.into());
        payload
    }

    pub fn to_workspace_record(&self) -> LinkWorkspaceRecord {
        workspace_record("link_replay_record", self.to_dict())
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct CommunicationLinkRunResult {
    pub link_object: CommunicationLinkSimulation,
    pub statistics_archive: CommunicationLinkBitErrorStatisticsArchive,
    pub replay_record: CommunicationLinkReplayRecord,
}

impl CommunicationLinkRunResult {
    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert("link_object".to_string(), self.link_object.to_dict().into());
        payload.insert(
            "statistics_archive".to_string(),
            self.statistics_archive.to_dict().into(),
        );
        payload.insert(
            "replay_record".to_string(),
            self.replay_record.to_dict().into(),
        );
        payload
    }

    pub fn to_workspace_record(&self) -> LinkWorkspaceRecord {
        workspace_record("link_run_result", self.to_dict())
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct CommunicationLinkScenarioRunCollection {
    pub table_id: String,
    pub run_results: Vec<CommunicationLinkRunResult>,
    pub version_tag: &'static str,
}

impl CommunicationLinkScenarioRunCollection {
    pub fn new(
        table_id: String,
        run_results: Vec<CommunicationLinkRunResult>,
    ) -> Result<Self, LinkSimulationError> {
        if run_results.is_empty() {
            return Err(LinkSimulationError::InvalidConfig(
                "run collection must contain at least one result",
            ));
        }

        let mut seen = BTreeSet::new();
        for result in &run_results {
            let scenario_name = result.link_object.scenario_config.scenario_name.trim();
            if !seen.insert(scenario_name.to_string()) {
                return Err(LinkSimulationError::DuplicateScenario(
                    scenario_name.to_string(),
                ));
            }
        }

        Ok(Self {
            table_id,
            run_results,
            version_tag: HALA_COMM_LINK_VERSION_TAG,
        })
    }

    pub fn scenario_count(&self) -> usize {
        self.run_results.len()
    }

    pub fn total_bit_errors(&self) -> usize {
        self.run_results
            .iter()
            .map(|result| result.statistics_archive.bit_errors)
            .sum()
    }

    pub fn total_compared_bits(&self) -> usize {
        self.run_results
            .iter()
            .map(|result| result.statistics_archive.compared_bits)
            .sum()
    }

    pub fn get(
        &self,
        scenario_name: &str,
    ) -> Result<&CommunicationLinkRunResult, LinkSimulationError> {
        let key = scenario_name.trim();
        self.run_results
            .iter()
            .find(|result| result.link_object.scenario_config.scenario_name.trim() == key)
            .ok_or_else(|| LinkSimulationError::UnknownScenario(key.to_string()))
    }

    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert("table_id".to_string(), self.table_id.clone().into());
        payload.insert("version_tag".to_string(), self.version_tag.into());
        payload.insert(
            "run_results".to_string(),
            LinkValue::List(
                self.run_results
                    .iter()
                    .map(|result| result.to_dict().into())
                    .collect(),
            ),
        );
        payload.insert(
            "scenario_count".to_string(),
            unsigned_value(self.scenario_count()),
        );
        payload.insert(
            "total_bit_errors".to_string(),
            unsigned_value(self.total_bit_errors()),
        );
        payload.insert(
            "total_compared_bits".to_string(),
            unsigned_value(self.total_compared_bits()),
        );
        payload
    }

    pub fn to_workspace_record(&self) -> LinkWorkspaceRecord {
        workspace_record("link_run_collection", self.to_dict())
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct CommunicationLinkSimulation {
    pub scenario_config: CommunicationLinkScenarioConfig,
    pub simulation_id: String,
    pub version_tag: &'static str,
}

impl CommunicationLinkSimulation {
    pub fn new(
        mut scenario_config: CommunicationLinkScenarioConfig,
    ) -> Result<Self, LinkSimulationError> {
        scenario_config.scenario_name = scenario_config.scenario_name.trim().to_string();
        scenario_config.validate()?;
        let digest = stable_digest(&scenario_fingerprint(&scenario_config));
        Ok(Self {
            simulation_id: format!(
                "comm.link.{}.{}",
                slug(&scenario_config.scenario_name),
                &digest[..12]
            ),
            scenario_config,
            version_tag: HALA_COMM_LINK_VERSION_TAG,
        })
    }

    pub fn run(
        &self,
        bits: Option<&[u8]>,
        seed: Option<u64>,
    ) -> Result<CommunicationLinkRunResult, LinkSimulationError> {
        self.scenario_config.validate()?;
        let run_seed = seed.unwrap_or(self.scenario_config.random_seed);
        let mut rng = SimpleRng::new(run_seed);

        let source_bits = match bits {
            Some(value) => {
                validate_bits(value)?;
                value.to_vec()
            }
            None => generate_bits(self.scenario_config.num_bits, &mut rng),
        };

        let mut total_errors = 0usize;
        let mut total_compared_bits = 0usize;
        let mut total_frames = 0usize;
        let mut total_frame_errors = 0usize;
        let mut total_encoded_bits = 0usize;
        let mut total_symbols = 0usize;
        let mut total_signal_energy = 0.0;
        let mut total_noise_energy = 0.0;
        let mut total_reference_energy = 0.0;
        let mut total_equalized_error_energy = 0.0;
        let mut total_channel_gain = 0.0;
        let mut total_channel_samples = 0usize;
        let mut replay_record: Option<CommunicationLinkReplayRecord> = None;

        let frame_size = self.scenario_config.frame_size;
        let preview_bits = self.scenario_config.replay_preview_bits;
        let preview_symbols = self.scenario_config.replay_preview_symbols;

        for (frame_index, frame_bits) in source_bits.chunks(frame_size).enumerate() {
            let (encoded_bits, coding_pad_bits) = encode_bits(frame_bits, &self.scenario_config)?;
            let (tx_symbols, modulation_pad_bits) =
                modulate_bits(&encoded_bits, &self.scenario_config);
            let reference_power = if tx_symbols.is_empty() {
                0.0
            } else {
                tx_symbols
                    .iter()
                    .map(|sample| sample.magnitude_sq())
                    .sum::<f64>()
                    / tx_symbols.len() as f64
            };
            let (rx_symbols, equalized_symbols, channel_coeffs) =
                apply_channel(&tx_symbols, &self.scenario_config, &mut rng);
            let decoded_bits = if self.scenario_config.coding_scheme == LinkCodingScheme::Polar {
                let rx_encoded_llr = demodulate_llr(
                    &equalized_symbols,
                    &self.scenario_config,
                    &channel_coeffs,
                    reference_power,
                    encoded_bits.len(),
                );
                decode_polar_bits(
                    &rx_encoded_llr,
                    &self.scenario_config,
                    frame_bits.len(),
                    coding_pad_bits,
                )?
            } else {
                let rx_encoded_bits = demodulate_bits(
                    &equalized_symbols,
                    &self.scenario_config,
                    encoded_bits.len(),
                );
                decode_bits(
                    &rx_encoded_bits,
                    &self.scenario_config,
                    frame_bits.len(),
                    coding_pad_bits,
                )?
            };

            let compared_bits = frame_bits.len().min(decoded_bits.len());
            let frame_errors = frame_bits
                .iter()
                .zip(decoded_bits.iter())
                .take(compared_bits)
                .filter(|(lhs, rhs)| lhs != rhs)
                .count();

            total_errors += frame_errors;
            total_compared_bits += compared_bits;
            total_frames += 1;
            total_frame_errors += usize::from(frame_errors > 0);
            total_encoded_bits += encoded_bits.len();
            total_symbols += tx_symbols.len();

            let mut frame_signal_energy = 0.0;
            let mut frame_noise_energy = 0.0;
            let mut frame_reference_energy = 0.0;
            let mut frame_equalized_error_energy = 0.0;
            let mut frame_channel_gain = 0.0;
            for index in 0..tx_symbols.len() {
                let clean = channel_coeffs[index].mul(tx_symbols[index]);
                frame_signal_energy += clean.magnitude_sq();
                frame_noise_energy += rx_symbols[index]
                    .add(ComplexSample::new(-clean.re, -clean.im))
                    .magnitude_sq();
                frame_reference_energy += tx_symbols[index].magnitude_sq();
                frame_equalized_error_energy += equalized_symbols[index]
                    .add(ComplexSample::new(
                        -tx_symbols[index].re,
                        -tx_symbols[index].im,
                    ))
                    .magnitude_sq();
                frame_channel_gain += channel_coeffs[index].magnitude();
            }
            total_signal_energy += frame_signal_energy;
            total_noise_energy += frame_noise_energy;
            total_reference_energy += frame_reference_energy;
            total_equalized_error_energy += frame_equalized_error_energy;
            total_channel_gain += frame_channel_gain;
            total_channel_samples += channel_coeffs.len();

            if replay_record.is_none() {
                let record_digest = stable_digest(&format!(
                    "{}:{}:{}",
                    self.simulation_id, run_seed, frame_index
                ));
                replay_record = Some(CommunicationLinkReplayRecord {
                    simulation_id: self.simulation_id.clone(),
                    scenario_name: self.scenario_config.scenario_name.clone(),
                    record_id: format!(
                        "replay.{}.{}",
                        slug(&self.scenario_config.scenario_name),
                        &record_digest[..12]
                    ),
                    random_seed: run_seed,
                    frame_index,
                    source_bit_count: frame_bits.len(),
                    encoded_bit_count: encoded_bits.len(),
                    symbol_count: tx_symbols.len(),
                    coding_pad_bits,
                    modulation_pad_bits,
                    tx_bits_preview: frame_bits.iter().copied().take(preview_bits).collect(),
                    encoded_bits_preview: encoded_bits.iter().copied().take(preview_bits).collect(),
                    decoded_bits_preview: decoded_bits.iter().copied().take(preview_bits).collect(),
                    channel_coeff_real_preview: channel_coeffs
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.re)
                        .collect(),
                    channel_coeff_imag_preview: channel_coeffs
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.im)
                        .collect(),
                    tx_symbol_real_preview: tx_symbols
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.re)
                        .collect(),
                    tx_symbol_imag_preview: tx_symbols
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.im)
                        .collect(),
                    rx_symbol_real_preview: rx_symbols
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.re)
                        .collect(),
                    rx_symbol_imag_preview: rx_symbols
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.im)
                        .collect(),
                    equalized_symbol_real_preview: equalized_symbols
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.re)
                        .collect(),
                    equalized_symbol_imag_preview: equalized_symbols
                        .iter()
                        .take(preview_symbols)
                        .map(|sample| sample.im)
                        .collect(),
                    version_tag: HALA_COMM_LINK_VERSION_TAG,
                });
            }
        }

        let replay_record = replay_record.ok_or(LinkSimulationError::EmptyBits)?;
        let measured_snr_db = if total_noise_energy <= 0.0 {
            f64::INFINITY
        } else {
            10.0 * (total_signal_energy / total_noise_energy).log10()
        };
        let average_evm_percent = if total_reference_energy <= 0.0 {
            0.0
        } else {
            100.0 * (total_equalized_error_energy / total_reference_energy).sqrt()
        };

        let statistics_archive = CommunicationLinkBitErrorStatisticsArchive {
            simulation_id: self.simulation_id.clone(),
            scenario_name: self.scenario_config.scenario_name.clone(),
            modulation: self.scenario_config.modulation,
            channel_model: self.scenario_config.channel_model,
            coding_scheme: self.scenario_config.coding_scheme,
            requested_snr_db: self.scenario_config.snr_db,
            compared_bits: total_compared_bits,
            bit_errors: total_errors,
            frame_count: total_frames,
            frame_errors: total_frame_errors,
            total_source_bits: source_bits.len(),
            total_encoded_bits,
            total_symbols,
            bits_per_symbol: self.scenario_config.bits_per_symbol(),
            code_rate: self.scenario_config.code_rate(),
            measured_snr_db,
            average_evm_percent,
            average_channel_gain: total_channel_gain / total_channel_samples.max(1) as f64,
            signal_power: total_signal_energy / total_symbols.max(1) as f64,
            noise_power: total_noise_energy / total_symbols.max(1) as f64,
            version_tag: HALA_COMM_LINK_VERSION_TAG,
        };

        Ok(CommunicationLinkRunResult {
            link_object: self.clone(),
            statistics_archive,
            replay_record,
        })
    }

    pub fn to_dict(&self) -> LinkDict {
        let mut payload = LinkDict::new();
        payload.insert(
            "scenario_config".to_string(),
            self.scenario_config.to_dict().into(),
        );
        payload.insert(
            "simulation_id".to_string(),
            self.simulation_id.clone().into(),
        );
        payload.insert("version_tag".to_string(), self.version_tag.into());
        payload
    }

    pub fn to_workspace_record(&self) -> LinkWorkspaceRecord {
        workspace_record("link_simulation_object", self.to_dict())
    }
}

pub fn bpsk_modulate(bits: &[u8]) -> Vec<f64> {
    bits.iter()
        .map(|&bit| if bit == 0 { -1.0 } else { 1.0 })
        .collect()
}

pub fn bpsk_demodulate(signal: &[f64]) -> Vec<u8> {
    signal
        .iter()
        .map(|&sample| if sample >= 0.0 { 1 } else { 0 })
        .collect()
}

pub fn qpsk_modulate(bits: &[u8]) -> Vec<(f64, f64)> {
    let inv = 1.0 / 2.0f64.sqrt();
    bits.chunks(2)
        .map(|chunk| {
            let i = if chunk[0] == 0 { -inv } else { inv };
            let q = if chunk.get(1).copied().unwrap_or(0) == 1 {
                inv
            } else {
                -inv
            };
            (i, q)
        })
        .collect()
}

pub fn qpsk_demodulate(signal: &[(f64, f64)]) -> Vec<u8> {
    let mut bits = Vec::with_capacity(signal.len() * 2);
    for &(i, q) in signal {
        bits.push(if i >= 0.0 { 1 } else { 0 });
        bits.push(if q >= 0.0 { 1 } else { 0 });
    }
    bits
}

fn gray_encode(value: usize) -> usize {
    value ^ (value >> 1)
}

fn gray_decode(mut value: usize) -> usize {
    let mut decoded = value;
    while value > 0 {
        value >>= 1;
        decoded ^= value;
    }
    decoded
}

fn pack_bits(bits: &[u8], bits_per_symbol: usize) -> Vec<usize> {
    let mut symbols = Vec::with_capacity(bits.len() / bits_per_symbol);
    for chunk in bits.chunks(bits_per_symbol) {
        let mut value = 0usize;
        for &bit in chunk {
            value = (value << 1) | bit as usize;
        }
        symbols.push(value);
    }
    symbols
}

fn unpack_symbols(symbols: &[usize], bits_per_symbol: usize) -> Vec<u8> {
    let mut bits = Vec::with_capacity(symbols.len() * bits_per_symbol);
    for &symbol in symbols {
        for shift in (0..bits_per_symbol).rev() {
            bits.push(((symbol >> shift) & 1) as u8);
        }
    }
    bits
}

fn qam_average_power(order: usize) -> f64 {
    let side = integer_sqrt(order);
    let mut total_power = 0.0;
    for i in 0..side {
        for q in 0..side {
            let in_phase = 2.0 * i as f64 - (side - 1) as f64;
            let quadrature = 2.0 * q as f64 - (side - 1) as f64;
            total_power += in_phase * in_phase + quadrature * quadrature;
        }
    }
    total_power / order as f64
}

fn psk_modulate_symbols(data: &[usize], order: usize) -> Vec<(f64, f64)> {
    data.iter()
        .map(|&symbol| {
            let mapped = gray_decode(symbol);
            let angle = 2.0 * PI * mapped as f64 / order as f64;
            (angle.cos(), angle.sin())
        })
        .collect()
}

fn psk_demodulate_symbols(signal: &[(f64, f64)], order: usize) -> Vec<usize> {
    signal
        .iter()
        .map(|&(re, im)| {
            let mut phase = im.atan2(re);
            if phase < 0.0 {
                phase += 2.0 * PI;
            }
            let symbol = ((phase * order as f64) / (2.0 * PI)).round() as usize % order;
            gray_encode(symbol)
        })
        .collect()
}

fn qam_modulate_symbols(data: &[usize], order: usize) -> Vec<(f64, f64)> {
    let side = integer_sqrt(order);
    let bits_per_symbol = integer_log2(order);
    let bits_i = bits_per_symbol / 2;
    let bits_q = bits_per_symbol - bits_i;
    let avg_power = qam_average_power(order).sqrt();

    data.iter()
        .map(|&symbol| {
            let i_data = gray_decode((symbol >> bits_q) & ((1usize << bits_i) - 1));
            let q_data = gray_decode(symbol & ((1usize << bits_q) - 1));
            let in_phase = (2 * i_data) as f64 - (side - 1) as f64;
            let quadrature = (2 * q_data) as f64 - (side - 1) as f64;
            (in_phase / avg_power, quadrature / avg_power)
        })
        .collect()
}

fn qam_demodulate_symbols(signal: &[(f64, f64)], order: usize) -> Vec<usize> {
    let side = integer_sqrt(order);
    let bits_per_symbol = integer_log2(order);
    let bits_i = bits_per_symbol / 2;
    let bits_q = bits_per_symbol - bits_i;
    let avg_power = qam_average_power(order).sqrt();
    let mut data = Vec::with_capacity(signal.len());

    for &(re, im) in signal {
        let scaled_i = re * avg_power;
        let scaled_q = im * avg_power;
        let i_index =
            (((scaled_i + (side - 1) as f64) / 2.0).round()).clamp(0.0, (side - 1) as f64) as usize;
        let q_index =
            (((scaled_q + (side - 1) as f64) / 2.0).round()).clamp(0.0, (side - 1) as f64) as usize;
        let symbol = (gray_encode(i_index) << bits_q) | gray_encode(q_index);
        data.push(symbol);
    }

    data
}

pub fn qam16_modulate(bits: &[u8]) -> Vec<(f64, f64)> {
    let (padded, _) = pad_bits(bits, 4);
    let packed = pack_bits(&padded, 4);
    qam_modulate_symbols(&packed, 16)
}

pub fn qam16_demodulate(signal: &[(f64, f64)]) -> Vec<u8> {
    let symbols = qam_demodulate_symbols(signal, 16);
    unpack_symbols(&symbols, 4)
}

fn hamming_is_parity_position(position: usize) -> bool {
    position != 0 && (position & (position - 1)) == 0
}

pub fn awgn_channel(signal: &[f64], snr_db: f64, seed: u64) -> Vec<f64> {
    if signal.is_empty() {
        return Vec::new();
    }
    if snr_db.is_infinite() && snr_db.is_sign_positive() {
        return signal.to_vec();
    }

    let mut rng = SimpleRng::new(seed);
    let signal_power =
        signal.iter().map(|sample| sample * sample).sum::<f64>() / signal.len() as f64;
    if signal_power <= 1.0e-30 {
        return signal.to_vec();
    }

    let noise_power = signal_power / 10.0f64.powf(snr_db / 10.0);
    let sigma = noise_power.sqrt();
    signal
        .iter()
        .map(|&sample| sample + sigma * rng.normal())
        .collect()
}

pub fn rayleigh_fading(n: usize, seed: u64) -> Vec<f64> {
    let mut rng = SimpleRng::new(seed);
    (0..n)
        .map(|_| {
            let x = rng.normal();
            let y = rng.normal();
            (x * x + y * y).sqrt()
        })
        .collect()
}

fn hamming_encode(data: &[u8], r: usize) -> Result<Vec<u8>, LinkSimulationError> {
    let Some((n, k)) = hamming_block_lengths(r) else {
        return Err(LinkSimulationError::InvalidConfig(
            "hamming_r is too large for the target platform",
        ));
    };
    let (padded, _) = pad_bits(data, k);
    let mut encoded = Vec::with_capacity((padded.len() / k) * n);

    for block in padded.chunks(k) {
        let base = encoded.len();
        encoded.resize(base + n, 0);

        let mut data_index = 0usize;
        for position in 1..=n {
            if !hamming_is_parity_position(position) {
                encoded[base + position - 1] = block[data_index];
                data_index += 1;
            }
        }

        for parity_index in 0..r {
            let parity_position = 1usize << parity_index;
            let mut parity = 0u8;
            for position in 1..=n {
                if (position & parity_position) != 0 {
                    parity ^= encoded[base + position - 1];
                }
            }
            encoded[base + parity_position - 1] = parity;
        }
    }

    Ok(encoded)
}

fn hamming_decode(encoded: &[u8], r: usize) -> Result<Vec<u8>, LinkSimulationError> {
    let Some((n, k)) = hamming_block_lengths(r) else {
        return Err(LinkSimulationError::InvalidConfig(
            "hamming_r is too large for the target platform",
        ));
    };
    let mut decoded = Vec::with_capacity((encoded.len() / n) * k);

    for block in encoded.chunks(n) {
        if block.len() < n {
            break;
        }

        let mut corrected = block.to_vec();
        let mut syndrome = 0usize;
        for parity_index in 0..r {
            let mut parity = 0u8;
            for column in 1..=n {
                if ((column >> parity_index) & 1) == 1 {
                    parity ^= corrected[column - 1];
                }
            }
            syndrome |= (parity as usize) << parity_index;
        }

        if syndrome > 0 && syndrome <= n {
            corrected[syndrome - 1] ^= 1;
        }

        for position in 1..=n {
            if !hamming_is_parity_position(position) {
                decoded.push(corrected[position - 1]);
            }
        }
    }

    Ok(decoded)
}

pub fn hamming74_encode(data: &[u8]) -> Vec<u8> {
    hamming_encode(data, 3).expect("fixed Hamming(7,4) parameters should be valid")
}

pub fn hamming74_decode(encoded: &[u8]) -> Vec<u8> {
    hamming_decode(encoded, 3).expect("fixed Hamming(7,4) parameters should be valid")
}

pub fn repetition_encode(data: &[u8], factor: usize) -> Vec<u8> {
    if factor == 0 {
        return Vec::new();
    }

    let mut encoded = Vec::with_capacity(data.len().saturating_mul(factor));
    for &bit in data {
        for _ in 0..factor {
            encoded.push(bit);
        }
    }
    encoded
}

pub fn repetition_decode(encoded: &[u8], factor: usize) -> Vec<u8> {
    if factor == 0 {
        return Vec::new();
    }

    encoded
        .chunks_exact(factor)
        .map(|chunk| {
            let ones = chunk.iter().filter(|&&bit| bit != 0).count();
            if ones > factor / 2 {
                1
            } else {
                0
            }
        })
        .collect()
}

fn validate_polar_code(
    codeword_length: usize,
    info_length: usize,
) -> Result<(), LinkSimulationError> {
    if codeword_length < 2 || !is_power_of_two(codeword_length) {
        return Err(LinkSimulationError::InvalidConfig(
            "polar_codeword_length must be a power of two >= 2",
        ));
    }
    if info_length == 0 || info_length > codeword_length {
        return Err(LinkSimulationError::InvalidConfig(
            "polar_info_length must satisfy 0 < polar_info_length <= polar_codeword_length",
        ));
    }
    Ok(())
}

fn polar_frozen_bits(
    codeword_length: usize,
    info_length: usize,
) -> Result<Vec<usize>, LinkSimulationError> {
    validate_polar_code(codeword_length, info_length)?;

    let stages = integer_log2(codeword_length);
    let mut channels = vec![(-1.0f64).exp()];
    for _ in 0..stages {
        let mut next = vec![0.0; channels.len() * 2];
        for (index, value) in channels.iter().copied().enumerate() {
            next[2 * index] = (2.0 * value - value * value).clamp(0.0, 1.0);
            next[2 * index + 1] = (value * value).clamp(0.0, 1.0);
        }
        channels = next;
    }

    let mut order: Vec<usize> = (0..codeword_length).collect();
    order.sort_by(|lhs, rhs| {
        channels[*rhs]
            .total_cmp(&channels[*lhs])
            .then_with(|| lhs.cmp(rhs))
    });

    let mut frozen = order[..(codeword_length - info_length)].to_vec();
    frozen.sort_unstable();
    Ok(frozen)
}

fn polar_frozen_mask(
    codeword_length: usize,
    info_length: usize,
) -> Result<Vec<bool>, LinkSimulationError> {
    let frozen = polar_frozen_bits(codeword_length, info_length)?;
    let mut mask = vec![false; codeword_length];
    for index in frozen {
        mask[index] = true;
    }
    Ok(mask)
}

pub fn polar_encode(
    data: &[u8],
    codeword_length: usize,
    info_length: usize,
) -> Result<Vec<u8>, LinkSimulationError> {
    validate_bits(data)?;
    validate_polar_code(codeword_length, info_length)?;
    if data.len() != info_length {
        return Err(LinkSimulationError::InvalidConfig(
            "polar blocks must contain exactly polar_info_length bits",
        ));
    }

    let frozen_mask = polar_frozen_mask(codeword_length, info_length)?;
    let mut u = vec![0u8; codeword_length];
    let mut data_index = 0usize;
    for position in 0..codeword_length {
        if !frozen_mask[position] {
            u[position] = data[data_index];
            data_index += 1;
            if data_index == info_length {
                break;
            }
        }
    }

    let mut codeword = u;
    let mut step = 2usize;
    while step <= codeword_length {
        let half = step / 2;
        for block_start in (0..codeword_length).step_by(step) {
            for offset in 0..half {
                codeword[block_start + offset] ^= codeword[block_start + offset + half];
            }
        }
        step <<= 1;
    }

    Ok(codeword)
}

fn polar_f(a: &[f64], b: &[f64]) -> Vec<f64> {
    a.iter()
        .zip(b.iter())
        .map(|(&lhs, &rhs)| lhs.signum() * rhs.signum() * lhs.abs().min(rhs.abs()))
        .collect()
}

fn polar_g(a: &[f64], b: &[f64], beta: &[u8]) -> Vec<f64> {
    a.iter()
        .zip(b.iter())
        .zip(beta.iter())
        .map(|((&lhs, &rhs), &bit)| rhs + (1.0 - 2.0 * bit as f64) * lhs)
        .collect()
}

fn polar_sc_decode_node(alpha: &[f64], offset: usize, frozen_mask: &[bool]) -> (Vec<u8>, Vec<u8>) {
    if alpha.len() == 1 {
        let bit = if frozen_mask[offset] || alpha[0] >= 0.0 {
            0
        } else {
            1
        };
        return (vec![bit], vec![bit]);
    }

    let half = alpha.len() / 2;
    let alpha_left = polar_f(&alpha[..half], &alpha[half..]);
    let (beta_left, u_left) = polar_sc_decode_node(&alpha_left, offset, frozen_mask);
    let alpha_right = polar_g(&alpha[..half], &alpha[half..], &beta_left);
    let (beta_right, u_right) = polar_sc_decode_node(&alpha_right, offset + half, frozen_mask);

    let mut beta = Vec::with_capacity(alpha.len());
    for index in 0..half {
        beta.push(beta_left[index] ^ beta_right[index]);
    }
    beta.extend(beta_right.iter().copied());

    let mut u_hat = u_left;
    u_hat.extend(u_right);
    (beta, u_hat)
}

#[derive(Clone, Debug)]
struct PolarPathCandidate {
    metric: f64,
    beta: Vec<u8>,
    u_hat: Vec<u8>,
}

fn polar_path_metric_increment(llr: f64, bit: u8) -> f64 {
    let sign = if bit == 0 { 1.0 } else { -1.0 };
    let value = -sign * llr;
    if value > 0.0 {
        value + (-value).exp().ln_1p()
    } else {
        value.exp().ln_1p()
    }
}

fn polar_prune_candidates(
    mut candidates: Vec<PolarPathCandidate>,
    list_size: usize,
) -> Vec<PolarPathCandidate> {
    candidates.sort_by(|lhs, rhs| lhs.metric.total_cmp(&rhs.metric));
    candidates.truncate(list_size);
    candidates
}

fn polar_scl_decode_node(
    alpha: &[f64],
    offset: usize,
    frozen_mask: &[bool],
    list_size: usize,
) -> Vec<PolarPathCandidate> {
    if alpha.len() == 1 {
        if frozen_mask[offset] {
            return vec![PolarPathCandidate {
                metric: polar_path_metric_increment(alpha[0], 0),
                beta: vec![0],
                u_hat: vec![0],
            }];
        }
        return polar_prune_candidates(
            vec![
                PolarPathCandidate {
                    metric: polar_path_metric_increment(alpha[0], 0),
                    beta: vec![0],
                    u_hat: vec![0],
                },
                PolarPathCandidate {
                    metric: polar_path_metric_increment(alpha[0], 1),
                    beta: vec![1],
                    u_hat: vec![1],
                },
            ],
            list_size,
        );
    }

    let half = alpha.len() / 2;
    let alpha_left = polar_f(&alpha[..half], &alpha[half..]);
    let left_candidates = polar_scl_decode_node(&alpha_left, offset, frozen_mask, list_size);

    let mut combined = Vec::new();
    for left_candidate in &left_candidates {
        let alpha_right = polar_g(&alpha[..half], &alpha[half..], &left_candidate.beta);
        let right_candidates =
            polar_scl_decode_node(&alpha_right, offset + half, frozen_mask, list_size);
        for right_candidate in right_candidates {
            let mut beta = Vec::with_capacity(alpha.len());
            for index in 0..half {
                beta.push(left_candidate.beta[index] ^ right_candidate.beta[index]);
            }
            beta.extend(right_candidate.beta.iter().copied());

            let mut u_hat = left_candidate.u_hat.clone();
            u_hat.extend(right_candidate.u_hat.iter().copied());
            combined.push(PolarPathCandidate {
                metric: left_candidate.metric + right_candidate.metric,
                beta,
                u_hat,
            });
        }
    }

    polar_prune_candidates(combined, list_size)
}

pub fn polar_decode(
    llr: &[f64],
    codeword_length: usize,
    info_length: usize,
    decoder: LinkPolarDecoder,
    list_size: usize,
) -> Result<Vec<u8>, LinkSimulationError> {
    validate_polar_code(codeword_length, info_length)?;
    if llr.len() != codeword_length {
        return Err(LinkSimulationError::InvalidConfig(
            "polar llr blocks must contain exactly polar_codeword_length values",
        ));
    }
    if list_size == 0 {
        return Err(LinkSimulationError::InvalidConfig(
            "polar_list_size must be positive",
        ));
    }

    let frozen_mask = polar_frozen_mask(codeword_length, info_length)?;
    let decoded_u = match decoder {
        LinkPolarDecoder::Sc => polar_sc_decode_node(llr, 0, &frozen_mask).1,
        LinkPolarDecoder::Scl => polar_scl_decode_node(llr, 0, &frozen_mask, list_size)
            .into_iter()
            .next()
            .map(|candidate| candidate.u_hat)
            .unwrap_or_default(),
    };

    let mut info_bits = Vec::with_capacity(info_length);
    for (index, &bit) in decoded_u.iter().enumerate() {
        if !frozen_mask[index] {
            info_bits.push(bit);
            if info_bits.len() == info_length {
                break;
            }
        }
    }
    Ok(info_bits)
}

pub fn convolutional_encode(
    data: &[u8],
    constraint_length: usize,
    generators: &[u32],
) -> Result<Vec<u8>, LinkSimulationError> {
    validate_bits(data)?;
    let generator_values = parse_convolutional_generators(generators, constraint_length)?;
    Ok(convolutional_encode_unchecked(
        data,
        constraint_length,
        &generator_values,
    ))
}

pub fn viterbi_decode(
    encoded: &[u8],
    constraint_length: usize,
    generators: &[u32],
) -> Result<Vec<u8>, LinkSimulationError> {
    validate_bits(encoded)?;
    let generator_values = parse_convolutional_generators(generators, constraint_length)?;
    Ok(viterbi_decode_unchecked(
        encoded,
        constraint_length,
        &generator_values,
    ))
}

pub fn crc32(data: &[u8]) -> u32 {
    let mut crc: u32 = 0xFFFF_FFFF;
    for &byte in data {
        crc ^= byte as u32;
        for _ in 0..8 {
            crc = if crc & 1 != 0 {
                (crc >> 1) ^ 0xEDB8_8320
            } else {
                crc >> 1
            };
        }
    }
    crc ^ 0xFFFF_FFFF
}

pub fn entropy(probs: &[f64]) -> f64 {
    -probs
        .iter()
        .filter(|&&p| p > 0.0)
        .map(|&p| p * p.log2())
        .sum::<f64>()
}

pub fn mutual_information(joint: &[Vec<f64>]) -> f64 {
    if joint.is_empty() || joint[0].is_empty() {
        return 0.0;
    }

    let rows = joint.len();
    let cols = joint[0].len();
    let px: Vec<f64> = (0..rows).map(|i| joint[i].iter().sum()).collect();
    let py: Vec<f64> = (0..cols)
        .map(|j| (0..rows).map(|i| joint[i][j]).sum())
        .collect();

    let mut mi = 0.0;
    for i in 0..rows {
        for j in 0..cols {
            let pxy = joint[i][j];
            if pxy > 0.0 {
                mi += pxy * (pxy / (px[i] * py[j])).log2();
            }
        }
    }
    mi
}

pub fn channel_capacity_bsc(p: f64) -> f64 {
    if !(0.0..=1.0).contains(&p) {
        return f64::NAN;
    }
    if p == 0.0 || p == 1.0 {
        return 1.0;
    }
    1.0 + p * p.log2() + (1.0 - p) * (1.0 - p).log2()
}

pub fn ber(tx: &[u8], rx: &[u8]) -> f64 {
    if tx.is_empty() {
        return 0.0;
    }
    tx.iter()
        .zip(rx.iter())
        .filter(|(lhs, rhs)| lhs != rhs)
        .count() as f64
        / tx.len() as f64
}

pub fn default_link_scenario_config_table() -> CommunicationLinkScenarioConfigTable {
    CommunicationLinkScenarioConfigTable::new(vec![
        CommunicationLinkScenarioConfig {
            scenario_name: "awgn_bpsk_baseline".to_string(),
            modulation: LinkModulation::Bpsk,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::None,
            snr_db: 6.0,
            num_bits: 4096,
            frame_size: 512,
            random_seed: 11,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: DEFAULT_PREVIEW_BITS,
            replay_preview_symbols: DEFAULT_PREVIEW_SYMBOLS,
        },
        CommunicationLinkScenarioConfig {
            scenario_name: "rayleigh_qpsk_baseline".to_string(),
            modulation: LinkModulation::Qpsk,
            channel_model: LinkChannelModel::Rayleigh,
            coding_scheme: LinkCodingScheme::None,
            snr_db: 12.0,
            num_bits: 4096,
            frame_size: 512,
            random_seed: 19,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: DEFAULT_PREVIEW_BITS,
            replay_preview_symbols: DEFAULT_PREVIEW_SYMBOLS,
        },
        CommunicationLinkScenarioConfig {
            scenario_name: "rician_qam16_hamming".to_string(),
            modulation: LinkModulation::Qam16,
            channel_model: LinkChannelModel::Rician,
            coding_scheme: LinkCodingScheme::Hamming74,
            snr_db: 18.0,
            num_bits: 4096,
            frame_size: 512,
            random_seed: 23,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 6.0,
            path_loss_db: 0.0,
            replay_preview_bits: DEFAULT_PREVIEW_BITS,
            replay_preview_symbols: DEFAULT_PREVIEW_SYMBOLS,
        },
    ])
    .expect("built-in communication link scenarios must remain valid")
}

pub fn simulate_link(
    config: &CommunicationLinkScenarioConfig,
    bits: Option<&[u8]>,
    seed: Option<u64>,
) -> Result<CommunicationLinkRunResult, LinkSimulationError> {
    CommunicationLinkSimulation::new(config.clone())?.run(bits, seed)
}

pub fn simulate_link_table(
    table: &CommunicationLinkScenarioConfigTable,
    bits_by_scenario: Option<&BTreeMap<String, Vec<u8>>>,
    seed_overrides: Option<&BTreeMap<String, u64>>,
) -> Result<CommunicationLinkScenarioRunCollection, LinkSimulationError> {
    table.run(bits_by_scenario, seed_overrides)
}

fn qam16_axis_level(msb: u8, lsb: u8) -> f64 {
    match (msb, lsb) {
        (0, 0) => -3.0,
        (0, 1) => -1.0,
        (1, 1) => 1.0,
        (1, 0) => 3.0,
        _ => 0.0,
    }
}

fn qam16_axis_bits(value: f64) -> [u8; 2] {
    let threshold = 2.0 / 10.0f64.sqrt();
    if value < -threshold {
        [0, 0]
    } else if value < 0.0 {
        [0, 1]
    } else if value < threshold {
        [1, 1]
    } else {
        [1, 0]
    }
}

#[derive(Clone, Debug)]
struct ConvolutionalTrellis {
    next_state: Vec<[usize; 2]>,
    output_table: Vec<[Vec<u8>; 2]>,
}

fn validate_convolutional_trellis(
    constraint_length: usize,
    generators: &[u32],
) -> Result<(), LinkSimulationError> {
    if constraint_length < 2 {
        return Err(LinkSimulationError::InvalidConfig(
            "trellis_constraint_length must be at least 2",
        ));
    }
    if constraint_length > usize::BITS as usize || constraint_length >= u64::BITS as usize {
        return Err(LinkSimulationError::InvalidConfig(
            "trellis_constraint_length exceeds supported platform width",
        ));
    }
    if generators.is_empty() {
        return Err(LinkSimulationError::InvalidConfig(
            "trellis_generators must not be empty",
        ));
    }

    for &generator in generators {
        let parsed = parse_octal_generator(generator)?;
        if parsed == 0 {
            return Err(LinkSimulationError::InvalidConfig(
                "trellis_generators must contain positive octal polynomials",
            ));
        }
        if parsed >> constraint_length != 0 {
            return Err(LinkSimulationError::InvalidConfig(
                "trellis_generators must fit within trellis_constraint_length bits",
            ));
        }
    }

    Ok(())
}

fn parse_convolutional_generators(
    generators: &[u32],
    constraint_length: usize,
) -> Result<Vec<u64>, LinkSimulationError> {
    validate_convolutional_trellis(constraint_length, generators)?;
    generators
        .iter()
        .map(|&generator| parse_octal_generator(generator))
        .collect()
}

fn parse_octal_generator(generator: u32) -> Result<u64, LinkSimulationError> {
    let text = generator.to_string();
    if text
        .as_bytes()
        .iter()
        .any(|digit| !(b'0'..=b'7').contains(digit))
    {
        return Err(LinkSimulationError::InvalidConfig(
            "trellis_generators must contain positive octal polynomials",
        ));
    }
    u64::from_str_radix(&text, 8).map_err(|_| {
        LinkSimulationError::InvalidConfig(
            "trellis_generators must contain positive octal polynomials",
        )
    })
}

fn build_convolutional_trellis(
    constraint_length: usize,
    generator_values: &[u64],
) -> ConvolutionalTrellis {
    let memory_order = constraint_length - 1;
    let n_states = 1usize << memory_order;
    let mut next_state = vec![[0usize; 2]; n_states];
    let mut output_table = Vec::with_capacity(n_states);

    for state in 0..n_states {
        let mut state_outputs = [
            Vec::with_capacity(generator_values.len()),
            Vec::with_capacity(generator_values.len()),
        ];

        for input_bit in 0..=1usize {
            next_state[state][input_bit] = if memory_order == 0 {
                0
            } else {
                (input_bit << (memory_order - 1)) | (state >> 1)
            };

            let register = ((input_bit as u64) << memory_order) | state as u64;
            state_outputs[input_bit] = generator_values
                .iter()
                .map(|&generator| ((register & generator).count_ones() & 1) as u8)
                .collect();
        }

        output_table.push(state_outputs);
    }

    ConvolutionalTrellis {
        next_state,
        output_table,
    }
}

fn convolutional_encode_unchecked(
    data: &[u8],
    constraint_length: usize,
    generator_values: &[u64],
) -> Vec<u8> {
    let memory_order = constraint_length - 1;
    let mut register = 0u64;
    let mut encoded = Vec::with_capacity(data.len().saturating_mul(generator_values.len()));

    for &bit in data {
        register = ((bit as u64) << memory_order) | (register >> 1);
        for &generator in generator_values {
            encoded.push(((register & generator).count_ones() & 1) as u8);
        }
    }

    encoded
}

fn viterbi_decode_unchecked(
    encoded: &[u8],
    constraint_length: usize,
    generator_values: &[u64],
) -> Vec<u8> {
    let trellis = build_convolutional_trellis(constraint_length, generator_values);
    let output_width = generator_values.len();
    let n_states = trellis.next_state.len();
    let n_symbols = encoded.len() / output_width;
    let received = &encoded[..n_symbols * output_width];

    let mut path_metric = vec![f64::INFINITY; n_states];
    path_metric[0] = 0.0;

    let mut survivor_prev = vec![0usize; (n_symbols + 1) * n_states];
    let mut survivor_input = vec![0u8; (n_symbols + 1) * n_states];

    for symbol_index in 0..n_symbols {
        let symbol_offset = symbol_index * output_width;
        let symbol = &received[symbol_offset..symbol_offset + output_width];
        let mut new_metric = vec![f64::INFINITY; n_states];

        for state in 0..n_states {
            if !path_metric[state].is_finite() {
                continue;
            }

            for input_bit in 0..=1usize {
                let next_state = trellis.next_state[state][input_bit];
                let expected = &trellis.output_table[state][input_bit];
                let branch_metric = symbol
                    .iter()
                    .zip(expected.iter())
                    .filter(|(received_bit, expected_bit)| received_bit != expected_bit)
                    .count() as f64;
                let total_metric = path_metric[state] + branch_metric;

                if total_metric < new_metric[next_state] {
                    let survivor_index = (symbol_index + 1) * n_states + next_state;
                    new_metric[next_state] = total_metric;
                    survivor_prev[survivor_index] = state;
                    survivor_input[survivor_index] = input_bit as u8;
                }
            }
        }

        path_metric = new_metric;
    }

    let mut state = path_metric
        .iter()
        .enumerate()
        .min_by(|(_, lhs), (_, rhs)| lhs.total_cmp(rhs))
        .map(|(index, _)| index)
        .unwrap_or(0);
    let mut decoded = vec![0u8; n_symbols];

    for symbol_index in (1..=n_symbols).rev() {
        let survivor_index = symbol_index * n_states + state;
        decoded[symbol_index - 1] = survivor_input[survivor_index];
        state = survivor_prev[survivor_index];
    }

    decoded
}

fn validate_bits(bits: &[u8]) -> Result<(), LinkSimulationError> {
    if bits.is_empty() {
        return Err(LinkSimulationError::EmptyBits);
    }
    for (index, &bit) in bits.iter().enumerate() {
        if bit > 1 {
            return Err(LinkSimulationError::InvalidBit { index, value: bit });
        }
    }
    Ok(())
}

fn lookup_scenario_value<'a, T>(
    scenario_name: &str,
    values: &'a BTreeMap<String, T>,
) -> Option<&'a T> {
    values
        .iter()
        .find(|(key, _)| key.trim() == scenario_name.trim())
        .map(|(_, value)| value)
}

fn generate_bits(count: usize, rng: &mut SimpleRng) -> Vec<u8> {
    (0..count)
        .map(|_| if rng.next_f64() >= 0.5 { 1 } else { 0 })
        .collect()
}

fn pad_bits(bits: &[u8], multiple: usize) -> (Vec<u8>, usize) {
    let pad = (multiple - (bits.len() % multiple)) % multiple;
    if pad == 0 {
        return (bits.to_vec(), 0);
    }
    let mut padded = bits.to_vec();
    padded.resize(bits.len() + pad, 0);
    (padded, pad)
}

fn encode_bits(
    bits: &[u8],
    config: &CommunicationLinkScenarioConfig,
) -> Result<(Vec<u8>, usize), LinkSimulationError> {
    match config.coding_scheme {
        LinkCodingScheme::None => Ok((bits.to_vec(), 0)),
        LinkCodingScheme::Hamming74 => {
            let (padded, pad_bits) = pad_bits(bits, 4);
            Ok((hamming74_encode(&padded), pad_bits))
        }
        LinkCodingScheme::Hamming => {
            let Some((_, block_k)) = hamming_block_lengths(config.hamming_r) else {
                return Err(LinkSimulationError::InvalidConfig(
                    "hamming_r is too large for the target platform",
                ));
            };
            let (padded, pad_bits) = pad_bits(bits, block_k);
            Ok((hamming_encode(&padded, config.hamming_r)?, pad_bits))
        }
        LinkCodingScheme::Repetition => Ok((repetition_encode(bits, config.repetition_factor), 0)),
        LinkCodingScheme::Convolutional => Ok((
            convolutional_encode(
                bits,
                config.trellis_constraint_length,
                &config.trellis_generators,
            )?,
            0,
        )),
        LinkCodingScheme::Polar => {
            let (padded, pad_bits) = pad_bits(bits, config.polar_info_length);
            let mut encoded = Vec::with_capacity(
                (padded.len() / config.polar_info_length) * config.polar_codeword_length,
            );
            for block in padded.chunks(config.polar_info_length) {
                encoded.extend(polar_encode(
                    block,
                    config.polar_codeword_length,
                    config.polar_info_length,
                )?);
            }
            Ok((encoded, pad_bits))
        }
    }
}

fn decode_bits(
    encoded_bits: &[u8],
    config: &CommunicationLinkScenarioConfig,
    target_bits: usize,
    coding_pad_bits: usize,
) -> Result<Vec<u8>, LinkSimulationError> {
    match config.coding_scheme {
        LinkCodingScheme::None => Ok(encoded_bits.iter().copied().take(target_bits).collect()),
        LinkCodingScheme::Hamming74 => {
            let mut decoded = hamming74_decode(encoded_bits);
            if coding_pad_bits > 0 && coding_pad_bits <= decoded.len() {
                decoded.truncate(decoded.len() - coding_pad_bits);
            }
            decoded.truncate(target_bits);
            Ok(decoded)
        }
        LinkCodingScheme::Hamming => {
            let mut decoded = hamming_decode(encoded_bits, config.hamming_r)?;
            if coding_pad_bits > 0 && coding_pad_bits <= decoded.len() {
                decoded.truncate(decoded.len() - coding_pad_bits);
            }
            decoded.truncate(target_bits);
            Ok(decoded)
        }
        LinkCodingScheme::Repetition => {
            let mut decoded = repetition_decode(encoded_bits, config.repetition_factor);
            decoded.truncate(target_bits);
            Ok(decoded)
        }
        LinkCodingScheme::Convolutional => {
            let mut decoded = viterbi_decode(
                encoded_bits,
                config.trellis_constraint_length,
                &config.trellis_generators,
            )?;
            decoded.truncate(target_bits);
            Ok(decoded)
        }
        LinkCodingScheme::Polar => Err(LinkSimulationError::InvalidConfig(
            "polar decoding requires soft llr inputs",
        )),
    }
}

fn decode_polar_bits(
    llr: &[f64],
    config: &CommunicationLinkScenarioConfig,
    target_bits: usize,
    coding_pad_bits: usize,
) -> Result<Vec<u8>, LinkSimulationError> {
    let usable = (llr.len() / config.polar_codeword_length) * config.polar_codeword_length;
    let mut decoded =
        Vec::with_capacity((usable / config.polar_codeword_length) * config.polar_info_length);
    for block in llr[..usable].chunks(config.polar_codeword_length) {
        decoded.extend(polar_decode(
            block,
            config.polar_codeword_length,
            config.polar_info_length,
            config.polar_decoder,
            config.polar_list_size,
        )?);
    }
    if coding_pad_bits > 0 && coding_pad_bits <= decoded.len() {
        decoded.truncate(decoded.len() - coding_pad_bits);
    }
    decoded.truncate(target_bits);
    Ok(decoded)
}

fn modulate_bits(
    bits: &[u8],
    config: &CommunicationLinkScenarioConfig,
) -> (Vec<ComplexSample>, usize) {
    match config.modulation {
        LinkModulation::Bpsk => (
            bpsk_modulate(bits)
                .into_iter()
                .map(|value| ComplexSample::new(value, 0.0))
                .collect(),
            0,
        ),
        LinkModulation::Qpsk => {
            let (padded, pad_bits) = pad_bits(bits, 2);
            let symbols = qpsk_modulate(&padded)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, pad_bits)
        }
        LinkModulation::Psk => {
            let bits_per_symbol = config.bits_per_symbol();
            let (padded, pad_bits) = pad_bits(bits, bits_per_symbol);
            let packed = pack_bits(&padded, bits_per_symbol);
            let symbols = psk_modulate_symbols(&packed, config.psk_order)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, pad_bits)
        }
        LinkModulation::Qam16 => {
            let (padded, pad_bits) = pad_bits(bits, 4);
            let symbols = qam16_modulate(&padded)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, pad_bits)
        }
        LinkModulation::Qam => {
            let bits_per_symbol = config.bits_per_symbol();
            let (padded, pad_bits) = pad_bits(bits, bits_per_symbol);
            let packed = pack_bits(&padded, bits_per_symbol);
            let symbols = qam_modulate_symbols(&packed, config.qam_order)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, pad_bits)
        }
    }
}

fn demodulate_bits(
    symbols: &[ComplexSample],
    config: &CommunicationLinkScenarioConfig,
    target_encoded_bits: usize,
) -> Vec<u8> {
    let tuples: Vec<(f64, f64)> = symbols
        .iter()
        .map(|sample| (sample.re, sample.im))
        .collect();
    let mut bits = match config.modulation {
        LinkModulation::Bpsk => {
            let real: Vec<f64> = tuples.iter().map(|(re, _)| *re).collect();
            bpsk_demodulate(&real)
        }
        LinkModulation::Qpsk => qpsk_demodulate(&tuples),
        LinkModulation::Psk => {
            let packed = psk_demodulate_symbols(&tuples, config.psk_order);
            unpack_symbols(&packed, config.bits_per_symbol())
        }
        LinkModulation::Qam16 => qam16_demodulate(&tuples),
        LinkModulation::Qam => {
            let packed = qam_demodulate_symbols(&tuples, config.qam_order);
            unpack_symbols(&packed, config.bits_per_symbol())
        }
    };
    bits.truncate(target_encoded_bits);
    bits
}

fn constellation_map(
    config: &CommunicationLinkScenarioConfig,
) -> (Vec<ComplexSample>, Vec<Vec<u8>>) {
    match config.modulation {
        LinkModulation::Bpsk => (
            vec![ComplexSample::new(-1.0, 0.0), ComplexSample::new(1.0, 0.0)],
            vec![vec![0], vec![1]],
        ),
        LinkModulation::Qpsk => {
            let labels = vec![vec![0, 0], vec![0, 1], vec![1, 0], vec![1, 1]];
            let flat_bits: Vec<u8> = labels.iter().flatten().copied().collect();
            let symbols = qpsk_modulate(&flat_bits)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, labels)
        }
        LinkModulation::Psk => {
            let bits_per_symbol = config.bits_per_symbol();
            let values: Vec<usize> = (0..config.psk_order).collect();
            let labels = unpack_symbols(&values, bits_per_symbol)
                .chunks(bits_per_symbol)
                .map(|chunk| chunk.to_vec())
                .collect();
            let symbols = psk_modulate_symbols(&values, config.psk_order)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, labels)
        }
        LinkModulation::Qam16 => {
            let values: Vec<usize> = (0..16).collect();
            let labels = unpack_symbols(&values, 4)
                .chunks(4)
                .map(|chunk| chunk.to_vec())
                .collect();
            let flat_bits = unpack_symbols(&values, 4);
            let symbols = qam16_modulate(&flat_bits)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, labels)
        }
        LinkModulation::Qam => {
            let bits_per_symbol = config.bits_per_symbol();
            let values: Vec<usize> = (0..config.qam_order).collect();
            let labels = unpack_symbols(&values, bits_per_symbol)
                .chunks(bits_per_symbol)
                .map(|chunk| chunk.to_vec())
                .collect();
            let symbols = qam_modulate_symbols(&values, config.qam_order)
                .into_iter()
                .map(|(re, im)| ComplexSample::new(re, im))
                .collect();
            (symbols, labels)
        }
    }
}

fn equalized_noise_power(
    config: &CommunicationLinkScenarioConfig,
    channel_coeffs: &[ComplexSample],
    reference_power: f64,
) -> Vec<f64> {
    let base_noise_power = if config.snr_db.is_infinite() && config.snr_db.is_sign_positive() {
        0.0
    } else if reference_power <= 1.0e-30 {
        0.0
    } else {
        reference_power / 10.0f64.powf(config.snr_db / 10.0)
    };

    channel_coeffs
        .iter()
        .map(|coeff| base_noise_power / coeff.magnitude_sq().max(1.0e-12))
        .collect()
}

fn demodulate_llr(
    symbols: &[ComplexSample],
    config: &CommunicationLinkScenarioConfig,
    channel_coeffs: &[ComplexSample],
    reference_power: f64,
    target_encoded_bits: usize,
) -> Vec<f64> {
    let (constellation, labels) = constellation_map(config);
    let effective_noise = equalized_noise_power(config, channel_coeffs, reference_power);
    let bits_per_symbol = labels.first().map(|row| row.len()).unwrap_or(0);
    let mut llr = Vec::with_capacity(symbols.len().saturating_mul(bits_per_symbol));

    for (symbol_index, symbol) in symbols.iter().enumerate() {
        let noise = effective_noise
            .get(symbol_index)
            .copied()
            .unwrap_or(0.0)
            .max(1.0e-12);
        for bit_index in 0..bits_per_symbol {
            let mut min_zero = f64::INFINITY;
            let mut min_one = f64::INFINITY;
            for (point_index, point) in constellation.iter().enumerate() {
                let distance = symbol
                    .add(ComplexSample::new(-point.re, -point.im))
                    .magnitude_sq();
                if labels[point_index][bit_index] == 0 {
                    min_zero = min_zero.min(distance);
                } else {
                    min_one = min_one.min(distance);
                }
            }
            llr.push((min_one - min_zero) / noise);
        }
    }

    llr.truncate(target_encoded_bits);
    llr
}

fn apply_channel(
    tx_symbols: &[ComplexSample],
    config: &CommunicationLinkScenarioConfig,
    rng: &mut SimpleRng,
) -> (Vec<ComplexSample>, Vec<ComplexSample>, Vec<ComplexSample>) {
    let attenuation = 10.0f64.powf(-config.path_loss_db / 20.0).max(1.0e-15);
    let reference_power = if tx_symbols.is_empty() {
        0.0
    } else {
        tx_symbols
            .iter()
            .map(|sample| sample.magnitude_sq())
            .sum::<f64>()
            / tx_symbols.len() as f64
    };
    let mut channel_coeffs = Vec::with_capacity(tx_symbols.len());

    for _ in 0..tx_symbols.len() {
        let coeff = match config.channel_model {
            LinkChannelModel::Awgn => ComplexSample::new(attenuation, 0.0),
            LinkChannelModel::Rayleigh => {
                let scale = attenuation / 2.0f64.sqrt();
                ComplexSample::new(scale * rng.normal(), scale * rng.normal())
            }
            LinkChannelModel::Rician => {
                let k = config.rician_k_factor;
                let los = if k > 0.0 { (k / (k + 1.0)).sqrt() } else { 0.0 };
                let scatter = 1.0 / (2.0 * (k + 1.0)).sqrt();
                ComplexSample::new(
                    attenuation * (los + scatter * rng.normal()),
                    attenuation * (scatter * rng.normal()),
                )
            }
        };
        channel_coeffs.push(coeff);
    }

    let clean: Vec<ComplexSample> = tx_symbols
        .iter()
        .zip(channel_coeffs.iter())
        .map(|(symbol, coeff)| coeff.mul(*symbol))
        .collect();
    let noise = complex_awgn(&clean, config.snr_db, rng, Some(reference_power));

    let noisy: Vec<ComplexSample> = clean
        .iter()
        .zip(noise.iter())
        .map(|(lhs, rhs)| lhs.add(*rhs))
        .collect();

    let equalized: Vec<ComplexSample> = noisy
        .iter()
        .zip(channel_coeffs.iter())
        .map(|(symbol, coeff)| {
            let safe_coeff = if coeff.magnitude() < 1.0e-12 {
                ComplexSample::new(1.0e-12, 0.0)
            } else {
                *coeff
            };
            symbol.div(safe_coeff)
        })
        .collect();

    (noisy, equalized, channel_coeffs)
}

fn complex_awgn(
    signal: &[ComplexSample],
    snr_db: f64,
    rng: &mut SimpleRng,
    reference_power: Option<f64>,
) -> Vec<ComplexSample> {
    if snr_db.is_infinite() && snr_db.is_sign_positive() {
        return vec![ComplexSample::default(); signal.len()];
    }

    let signal_power = reference_power.unwrap_or_else(|| {
        if signal.is_empty() {
            0.0
        } else {
            signal
                .iter()
                .map(|sample| sample.magnitude_sq())
                .sum::<f64>()
                / signal.len() as f64
        }
    });
    if signal_power <= 1.0e-30 {
        return vec![ComplexSample::default(); signal.len()];
    }

    let snr_linear = 10.0f64.powf(snr_db / 10.0);
    let noise_power = signal_power / snr_linear;
    let sigma = (noise_power / 2.0).sqrt();

    (0..signal.len())
        .map(|_| ComplexSample::new(sigma * rng.normal(), sigma * rng.normal()))
        .collect()
}

fn slug(value: &str) -> String {
    let mut slug = String::with_capacity(value.len());
    let mut previous_was_dash = false;
    for ch in value.trim().chars() {
        if ch.is_ascii_alphanumeric() {
            slug.push(ch.to_ascii_lowercase());
            previous_was_dash = false;
        } else if !previous_was_dash {
            slug.push('-');
            previous_was_dash = true;
        }
    }
    let trimmed = slug.trim_matches('-').to_string();
    if trimmed.is_empty() {
        "default".to_string()
    } else {
        trimmed
    }
}

fn stable_digest(value: &str) -> String {
    let digest = sha1_digest(value.as_bytes());
    let mut text = String::with_capacity(12);
    for byte in digest.iter().take(6) {
        let _ = write!(&mut text, "{byte:02x}");
    }
    text
}

fn sha1_digest(bytes: &[u8]) -> [u8; 20] {
    let mut h0 = 0x6745_2301u32;
    let mut h1 = 0xefcd_ab89u32;
    let mut h2 = 0x98ba_dcfeu32;
    let mut h3 = 0x1032_5476u32;
    let mut h4 = 0xc3d2_e1f0u32;

    let mut padded = bytes.to_vec();
    let bit_length = (padded.len() as u64) * 8;
    padded.push(0x80);
    while (padded.len() % 64) != 56 {
        padded.push(0);
    }
    padded.extend_from_slice(&bit_length.to_be_bytes());

    for chunk in padded.chunks_exact(64) {
        let mut words = [0u32; 80];
        for (index, word) in words.iter_mut().take(16).enumerate() {
            let base = index * 4;
            *word = u32::from_be_bytes([
                chunk[base],
                chunk[base + 1],
                chunk[base + 2],
                chunk[base + 3],
            ]);
        }
        for index in 16..80 {
            words[index] =
                (words[index - 3] ^ words[index - 8] ^ words[index - 14] ^ words[index - 16])
                    .rotate_left(1);
        }

        let mut a = h0;
        let mut b = h1;
        let mut c = h2;
        let mut d = h3;
        let mut e = h4;

        for (index, word) in words.iter().enumerate() {
            let (f, k) = match index {
                0..=19 => ((b & c) | ((!b) & d), 0x5a82_7999),
                20..=39 => (b ^ c ^ d, 0x6ed9_eba1),
                40..=59 => ((b & c) | (b & d) | (c & d), 0x8f1b_bcdc),
                _ => (b ^ c ^ d, 0xca62_c1d6),
            };
            let temp = a
                .rotate_left(5)
                .wrapping_add(f)
                .wrapping_add(e)
                .wrapping_add(k)
                .wrapping_add(*word);
            e = d;
            d = c;
            c = b.rotate_left(30);
            b = a;
            a = temp;
        }

        h0 = h0.wrapping_add(a);
        h1 = h1.wrapping_add(b);
        h2 = h2.wrapping_add(c);
        h3 = h3.wrapping_add(d);
        h4 = h4.wrapping_add(e);
    }

    let mut digest = [0u8; 20];
    digest[..4].copy_from_slice(&h0.to_be_bytes());
    digest[4..8].copy_from_slice(&h1.to_be_bytes());
    digest[8..12].copy_from_slice(&h2.to_be_bytes());
    digest[12..16].copy_from_slice(&h3.to_be_bytes());
    digest[16..20].copy_from_slice(&h4.to_be_bytes());
    digest
}

fn scenario_fingerprint(config: &CommunicationLinkScenarioConfig) -> String {
    let trellis_generators = config
        .trellis_generators
        .iter()
        .map(u32::to_string)
        .collect::<Vec<_>>()
        .join(",");
    let mut fingerprint = format!(
        "{}:{}:{}:{}:{:.6}:{:.6}:{:.6}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}",
        config.scenario_name.trim(),
        config.modulation.schema_name(),
        config.channel_model.as_str(),
        config.coding_scheme.schema_name(),
        config.snr_db,
        config.path_loss_db,
        config.rician_k_factor,
        config.num_bits,
        config.frame_size,
        config.random_seed,
        config.repetition_factor,
        config.replay_preview_bits,
        config.replay_preview_symbols,
        config.qam_order,
        config.psk_order,
        config.hamming_r,
        config.trellis_constraint_length,
        trellis_generators
    );
    if config.coding_scheme == LinkCodingScheme::Polar {
        let _ = write!(
            fingerprint,
            ":{}:{}:{}:{}",
            config.polar_codeword_length,
            config.polar_info_length,
            config.polar_decoder.as_str(),
            config.polar_list_size
        );
    }
    fingerprint
}

struct SimpleRng {
    state: u64,
}

impl SimpleRng {
    fn new(seed: u64) -> Self {
        Self {
            state: seed.wrapping_add(1).max(1),
        }
    }

    fn next_u64(&mut self) -> u64 {
        self.state ^= self.state << 13;
        self.state ^= self.state >> 7;
        self.state ^= self.state << 17;
        self.state
    }

    fn next_f64(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 / (1u64 << 53) as f64
    }

    fn normal(&mut self) -> f64 {
        let u1 = self.next_f64().max(1.0e-15);
        let u2 = self.next_f64();
        (-2.0 * u1.ln()).sqrt() * (2.0 * PI * u2).cos()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeMap;

    fn exact_awgn_config() -> CommunicationLinkScenarioConfig {
        CommunicationLinkScenarioConfig {
            scenario_name: "exact_awgn".to_string(),
            modulation: LinkModulation::Bpsk,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::None,
            snr_db: f64::INFINITY,
            num_bits: 64,
            frame_size: 16,
            random_seed: 5,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 8,
            replay_preview_symbols: 4,
        }
    }

    fn fixed_alias_config() -> CommunicationLinkScenarioConfig {
        CommunicationLinkScenarioConfig {
            scenario_name: "exact_awgn_qam16_hamming74".to_string(),
            modulation: LinkModulation::Qam16,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::Hamming74,
            snr_db: f64::INFINITY,
            num_bits: 44,
            frame_size: 22,
            random_seed: 41,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 22,
            replay_preview_symbols: 8,
        }
    }

    fn repetition_config() -> CommunicationLinkScenarioConfig {
        CommunicationLinkScenarioConfig {
            scenario_name: "repetition_link".to_string(),
            modulation: LinkModulation::Qpsk,
            channel_model: LinkChannelModel::Rayleigh,
            coding_scheme: LinkCodingScheme::Repetition,
            snr_db: 10.0,
            num_bits: 48,
            frame_size: 12,
            random_seed: 29,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 12,
            replay_preview_symbols: 6,
        }
    }

    fn convolutional_config() -> CommunicationLinkScenarioConfig {
        CommunicationLinkScenarioConfig {
            scenario_name: "exact_awgn_conv".to_string(),
            modulation: LinkModulation::Bpsk,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::Convolutional,
            snr_db: f64::INFINITY,
            num_bits: 96,
            frame_size: 24,
            random_seed: 31,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: 3,
            trellis_generators: vec![7, 5],
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 16,
            replay_preview_symbols: 8,
        }
    }

    fn generic_psk_config() -> CommunicationLinkScenarioConfig {
        CommunicationLinkScenarioConfig {
            scenario_name: "exact_awgn_psk8".to_string(),
            modulation: LinkModulation::Psk,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::None,
            snr_db: f64::INFINITY,
            num_bits: 72,
            frame_size: 24,
            random_seed: 37,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 18,
            replay_preview_symbols: 6,
        }
    }

    fn generic_qam_hamming_config() -> CommunicationLinkScenarioConfig {
        CommunicationLinkScenarioConfig {
            scenario_name: "exact_awgn_qam64_hamming1511".to_string(),
            modulation: LinkModulation::Qam,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::Hamming,
            snr_db: f64::INFINITY,
            num_bits: 44,
            frame_size: 22,
            random_seed: 41,
            qam_order: 64,
            psk_order: 8,
            hamming_r: 4,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 22,
            replay_preview_symbols: 8,
        }
    }

    fn polar_config() -> CommunicationLinkScenarioConfig {
        CommunicationLinkScenarioConfig {
            scenario_name: "exact_awgn_polar".to_string(),
            modulation: LinkModulation::Bpsk,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::Polar,
            snr_db: f64::INFINITY,
            num_bits: 96,
            frame_size: 24,
            random_seed: 47,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: 16,
            polar_info_length: 8,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: 8,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 16,
            replay_preview_symbols: 8,
        }
    }

    #[test]
    fn test_bpsk_roundtrip() {
        let bits = vec![0, 1, 1, 0, 1];
        let sig = bpsk_modulate(&bits);
        let dec = bpsk_demodulate(&sig);
        assert_eq!(bits, dec);
    }

    #[test]
    fn test_qam16_roundtrip() {
        let bits = vec![0, 0, 0, 1, 1, 1, 1, 0];
        let symbols = qam16_modulate(&bits);
        let decoded = qam16_demodulate(&symbols);
        assert_eq!(bits, decoded);
    }

    #[test]
    fn test_hamming() {
        let data = vec![1, 0, 1, 1];
        let enc = hamming74_encode(&data);
        let dec = hamming74_decode(&enc);
        assert_eq!(data, dec);
    }

    #[test]
    fn test_generic_hamming_roundtrip_corrects_single_error() {
        let data = vec![1, 0, 1, 1, 0, 1, 0, 0, 1, 1, 1];
        let encoded = hamming_encode(&data, 4).unwrap();
        let mut corrupted = encoded.clone();
        corrupted[7] ^= 1;
        let decoded = hamming_decode(&corrupted, 4).unwrap();

        assert_eq!(encoded.len(), 15);
        assert_eq!(decoded, data);
    }

    #[test]
    fn test_repetition_roundtrip() {
        let data = vec![1, 0, 1, 1, 0];
        let enc = repetition_encode(&data, 3);
        let dec = repetition_decode(&enc, 3);
        assert_eq!(data, dec);
    }

    #[test]
    fn test_generic_psk_symbol_roundtrip_uses_gray_mapping() {
        let bits = vec![0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 0];
        let packed = pack_bits(&bits, 3);
        let symbols = psk_modulate_symbols(&packed, 8);
        let decoded = unpack_symbols(&psk_demodulate_symbols(&symbols, 8), 3);

        assert_eq!(decoded, bits);
    }

    #[test]
    fn test_convolutional_codec_roundtrip_matches_encoder_state_order() {
        let bits = vec![1, 0, 1, 1, 0, 0, 1, 0];
        let encoded = convolutional_encode(&bits, 3, &[7, 5]).unwrap();
        let decoded = viterbi_decode(&encoded, 3, &[7, 5]).unwrap();

        assert_eq!(encoded.len(), bits.len() * 2);
        assert_eq!(&decoded[..bits.len()], bits.as_slice());
    }

    #[test]
    fn test_polar_sc_and_scl_round_trip_on_clean_llr() {
        let data = vec![1, 0, 1, 1, 0, 1, 0, 0];
        let codeword = polar_encode(&data, 16, 8).unwrap();
        let llr: Vec<f64> = codeword
            .iter()
            .map(|&bit| 24.0 * (1.0 - 2.0 * bit as f64))
            .collect();
        let sc = polar_decode(&llr, 16, 8, LinkPolarDecoder::Sc, 8).unwrap();
        let scl = polar_decode(&llr, 16, 8, LinkPolarDecoder::Scl, 8).unwrap();

        assert_eq!(sc, data);
        assert_eq!(scl, data);
    }

    #[test]
    fn test_default_scenario_table_contains_topic_18_defaults() {
        let table = default_link_scenario_config_table();
        assert_eq!(table.version_tag, HALA_COMM_LINK_VERSION_TAG);
        assert_eq!(table.scenarios.len(), 3);
        assert_eq!(
            table.get("awgn_bpsk_baseline").unwrap().modulation,
            LinkModulation::Bpsk
        );
        assert_eq!(
            table.get("rayleigh_qpsk_baseline").unwrap().channel_model,
            LinkChannelModel::Rayleigh
        );
        assert_eq!(
            table.get("rician_qam16_hamming").unwrap().coding_scheme,
            LinkCodingScheme::Hamming74
        );
    }

    #[test]
    fn test_topic_18_exports_use_frozen_schema_field_names() {
        let table = default_link_scenario_config_table();
        let table_payload = table.to_dict();
        let config = table.get("rician_qam16_hamming").unwrap();
        let config_payload = config.to_dict();
        let config_record = config.to_workspace_record();

        assert_eq!(
            table_payload.get("version_tag").and_then(LinkValue::as_str),
            Some(HALA_COMM_LINK_VERSION_TAG)
        );
        assert_eq!(
            table_payload
                .get("scenarios")
                .and_then(LinkValue::as_list)
                .map(|items| items.len()),
            Some(3)
        );
        assert_eq!(
            config_payload.get("modulation").and_then(LinkValue::as_str),
            Some("qam")
        );
        assert_eq!(
            config_payload
                .get("coding_scheme")
                .and_then(LinkValue::as_str),
            Some("hamming")
        );
        assert_eq!(
            config_payload.get("qam_order").and_then(LinkValue::as_u64),
            Some(16)
        );
        assert_eq!(
            config_payload.get("hamming_r").and_then(LinkValue::as_u64),
            Some(3)
        );
        assert_eq!(
            config_payload
                .get("bits_per_symbol")
                .and_then(LinkValue::as_u64),
            Some(4)
        );
        assert_eq!(config_record.artifact_family, "comm");
        assert_eq!(config_record.artifact_kind, "link_scenario_config");
        assert_eq!(
            config_record
                .payload
                .get("scenario_name")
                .and_then(LinkValue::as_str),
            Some("rician_qam16_hamming")
        );
    }

    #[test]
    fn test_link_simulation_is_deterministic_for_fixed_seed() {
        let config = exact_awgn_config();
        let bits = vec![0, 1, 1, 0, 1, 0, 0, 1, 1, 1, 0, 0];
        let first = simulate_link(&config, Some(&bits), Some(17)).unwrap();
        let second = simulate_link(&config, Some(&bits), Some(17)).unwrap();

        assert_eq!(
            first.link_object.simulation_id,
            second.link_object.simulation_id
        );
        assert_eq!(
            first.replay_record.record_id,
            second.replay_record.record_id
        );
        assert_eq!(
            first.statistics_archive.bit_errors,
            second.statistics_archive.bit_errors
        );
        assert_eq!(
            first.replay_record.tx_bits_preview,
            second.replay_record.tx_bits_preview
        );
        assert_eq!(
            first.replay_record.equalized_symbol_real_preview,
            second.replay_record.equalized_symbol_real_preview
        );
    }

    #[test]
    fn test_topic_18_stable_ids_match_python_exact_awgn_contract() {
        let config = exact_awgn_config();
        let simulation = CommunicationLinkSimulation::new(config.clone()).unwrap();
        let result = simulate_link(&config, None, Some(17)).unwrap();

        assert_eq!(
            simulation.simulation_id,
            "comm.link.exact-awgn.1c09fe5a70ed"
        );
        assert_eq!(
            result.replay_record.record_id,
            "replay.exact-awgn.00f38803ae4a"
        );
    }

    #[test]
    fn test_topic_18_stable_ids_match_python_fixed_alias_contract() {
        let config = fixed_alias_config();
        let simulation = CommunicationLinkSimulation::new(config.clone()).unwrap();
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(
            simulation.simulation_id,
            "comm.link.exact-awgn-qam16-hamming74.9fc62b125d48"
        );
        assert_eq!(
            result.replay_record.record_id,
            "replay.exact-awgn-qam16-hamming74.94e7094e2f3e"
        );
    }

    #[test]
    fn test_exact_awgn_path_has_zero_bit_errors() {
        let config = exact_awgn_config();
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.statistics_archive.ber(), 0.0);
        assert_eq!(result.statistics_archive.fer(), 0.0);
        assert!(result.statistics_archive.measured_snr_db.is_infinite());
        assert_eq!(result.replay_record.coding_pad_bits, 0);
    }

    #[test]
    fn test_link_run_result_exports_wrap_nested_objects_and_workspace_records() {
        let config = exact_awgn_config();
        let result = simulate_link(&config, None, None).unwrap();
        let payload = result.to_dict();
        let link_object = payload
            .get("link_object")
            .and_then(LinkValue::as_map)
            .expect("run result should export link_object map");
        let statistics = payload
            .get("statistics_archive")
            .and_then(LinkValue::as_map)
            .expect("run result should export statistics map");
        let replay = payload
            .get("replay_record")
            .and_then(LinkValue::as_map)
            .expect("run result should export replay map");
        let run_record = result.to_workspace_record();
        let stats_record = result.statistics_archive.to_workspace_record();
        let replay_record = result.replay_record.to_workspace_record();

        assert_eq!(
            link_object.get("version_tag").and_then(LinkValue::as_str),
            Some(HALA_COMM_LINK_VERSION_TAG)
        );
        assert_eq!(statistics.get("ber").and_then(LinkValue::as_f64), Some(0.0));
        assert_eq!(
            replay.get("coding_pad_bits").and_then(LinkValue::as_u64),
            Some(0)
        );
        assert_eq!(run_record.artifact_family, "comm");
        assert_eq!(run_record.artifact_kind, "link_run_result");
        assert_eq!(
            run_record
                .payload
                .get("link_object")
                .and_then(LinkValue::as_map)
                .and_then(|item| item.get("simulation_id"))
                .and_then(LinkValue::as_str),
            Some(result.link_object.simulation_id.as_str())
        );
        assert_eq!(
            run_record
                .payload
                .get("replay_record")
                .and_then(LinkValue::as_map)
                .and_then(|item| item.get("record_id"))
                .and_then(LinkValue::as_str),
            Some(result.replay_record.record_id.as_str())
        );
        assert_eq!(stats_record.artifact_family, "comm");
        assert_eq!(stats_record.artifact_kind, "bit_error_statistics_archive");
        assert_eq!(
            stats_record
                .payload
                .get("simulation_id")
                .and_then(LinkValue::as_str),
            Some(result.link_object.simulation_id.as_str())
        );
        assert_eq!(replay_record.artifact_kind, "link_replay_record");
        assert_eq!(
            replay_record
                .to_dict()
                .get("payload")
                .and_then(LinkValue::as_map)
                .and_then(|item| item.get("record_id"))
                .and_then(LinkValue::as_str),
            Some(result.replay_record.record_id.as_str())
        );
    }

    #[test]
    fn test_link_scenario_table_run_collects_results_and_workspace_records() {
        let table = default_link_scenario_config_table();
        let collection = simulate_link_table(&table, None, None).unwrap();
        let payload = collection.to_dict();
        let record = collection.to_workspace_record();

        assert_eq!(collection.scenario_count(), 3);
        assert!(collection.total_compared_bits() > 0);
        assert_eq!(
            payload.get("scenario_count").and_then(LinkValue::as_u64),
            Some(3)
        );
        assert_eq!(
            payload
                .get("run_results")
                .and_then(LinkValue::as_list)
                .map(|items| items.len()),
            Some(3)
        );
        assert_eq!(
            payload.get("total_bit_errors").and_then(LinkValue::as_u64),
            Some(collection.total_bit_errors() as u64)
        );
        assert_eq!(
            collection
                .get("awgn_bpsk_baseline")
                .unwrap()
                .link_object
                .scenario_config
                .scenario_name,
            "awgn_bpsk_baseline"
        );
        assert_eq!(record.artifact_family, "comm");
        assert_eq!(record.artifact_kind, "link_run_collection");
        assert_eq!(
            record.payload.get("table_id").and_then(LinkValue::as_str),
            Some(table.table_id.as_str())
        );
    }

    #[test]
    fn test_link_scenario_table_run_accepts_per_scenario_overrides() {
        let table = default_link_scenario_config_table();
        let bits = vec![0, 1, 1, 0, 1, 0, 0, 1];
        let mut bits_by_scenario = BTreeMap::new();
        bits_by_scenario.insert(" awgn_bpsk_baseline ".to_string(), bits.clone());
        let mut seed_overrides = BTreeMap::new();
        seed_overrides.insert(" awgn_bpsk_baseline ".to_string(), 101u64);

        let collection =
            simulate_link_table(&table, Some(&bits_by_scenario), Some(&seed_overrides)).unwrap();
        let direct = simulate_link(
            table.get("awgn_bpsk_baseline").unwrap(),
            Some(&bits),
            Some(101),
        )
        .unwrap();

        assert_eq!(
            collection
                .get("awgn_bpsk_baseline")
                .unwrap()
                .replay_record
                .record_id,
            direct.replay_record.record_id
        );
        assert_eq!(
            collection
                .get("awgn_bpsk_baseline")
                .unwrap()
                .statistics_archive
                .bit_errors,
            direct.statistics_archive.bit_errors
        );
    }

    #[test]
    fn test_link_scenario_table_run_rejects_unknown_override_keys() {
        let table = default_link_scenario_config_table();
        let mut seed_overrides = BTreeMap::new();
        seed_overrides.insert("missing_scenario".to_string(), 7u64);

        assert_eq!(
            simulate_link_table(&table, None, Some(&seed_overrides)),
            Err(LinkSimulationError::UnknownScenario(
                "missing_scenario".to_string()
            ))
        );
    }

    #[test]
    fn test_default_awgn_bpsk_scenario_stays_low_ber() {
        let table = default_link_scenario_config_table();
        let config = table.get("awgn_bpsk_baseline").unwrap();
        let result = simulate_link(config, None, None).unwrap();

        assert!(result.statistics_archive.ber() < 0.05);
        assert!(result.statistics_archive.measured_snr_db > 4.0);
        assert_eq!(result.statistics_archive.total_source_bits, 4096);
        assert_eq!(result.statistics_archive.bits_per_symbol, 1);
    }

    #[test]
    fn test_invalid_bits_are_rejected() {
        let config = exact_awgn_config();
        let err = simulate_link(&config, Some(&[0, 1, 2, 1]), None).unwrap_err();
        assert!(matches!(
            err,
            LinkSimulationError::InvalidBit { index: 2, value: 2 }
        ));
    }

    #[test]
    fn test_repetition_config_rejects_even_factor() {
        let mut config = repetition_config();
        config.repetition_factor = 4;

        assert!(matches!(
            config.validate(),
            Err(LinkSimulationError::InvalidConfig(
                "repetition_factor must be a positive odd integer"
            ))
        ));
    }

    #[test]
    fn test_repetition_link_simulation_is_deterministic_for_fixed_seed() {
        let config = repetition_config();
        let bits = vec![0, 1, 1, 0, 1, 0, 1, 1, 0, 0, 1, 0];
        let first = simulate_link(&config, Some(&bits), Some(43)).unwrap();
        let second = simulate_link(&config, Some(&bits), Some(43)).unwrap();

        assert_eq!(
            first.statistics_archive.bit_errors,
            second.statistics_archive.bit_errors
        );
        assert_eq!(
            first.statistics_archive.total_encoded_bits,
            second.statistics_archive.total_encoded_bits
        );
        assert_eq!(
            first.replay_record.record_id,
            second.replay_record.record_id
        );
        assert_eq!(
            first.replay_record.encoded_bits_preview,
            second.replay_record.encoded_bits_preview
        );
        assert_eq!(
            first.replay_record.channel_coeff_real_preview,
            second.replay_record.channel_coeff_real_preview
        );
    }

    #[test]
    fn test_convolutional_link_simulation_is_deterministic_for_fixed_seed() {
        let config = convolutional_config();
        let bits = vec![1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1];
        let first = simulate_link(&config, Some(&bits), Some(53)).unwrap();
        let second = simulate_link(&config, Some(&bits), Some(53)).unwrap();

        assert_eq!(
            first.statistics_archive.bit_errors,
            second.statistics_archive.bit_errors
        );
        assert_eq!(
            first.statistics_archive.total_encoded_bits,
            second.statistics_archive.total_encoded_bits
        );
        assert_eq!(
            first.replay_record.record_id,
            second.replay_record.record_id
        );
        assert_eq!(
            first.replay_record.encoded_bits_preview,
            second.replay_record.encoded_bits_preview
        );
        assert_eq!(
            first.replay_record.equalized_symbol_real_preview,
            second.replay_record.equalized_symbol_real_preview
        );
    }

    #[test]
    fn test_repetition_factor_changes_simulation_identity() {
        let config_a = repetition_config();
        let mut config_b = repetition_config();
        config_b.repetition_factor = 5;

        let first = CommunicationLinkSimulation::new(config_a).unwrap();
        let second = CommunicationLinkSimulation::new(config_b).unwrap();

        assert_ne!(first.simulation_id, second.simulation_id);
    }

    #[test]
    fn test_schema_backed_orders_change_simulation_identity() {
        let config_a = generic_psk_config();
        let mut config_b = generic_psk_config();
        config_b.psk_order = 16;

        let first = CommunicationLinkSimulation::new(config_a).unwrap();
        let second = CommunicationLinkSimulation::new(config_b).unwrap();

        assert_ne!(first.simulation_id, second.simulation_id);
    }

    #[test]
    fn test_exact_awgn_repetition_path_has_zero_bit_errors() {
        let mut config = repetition_config();
        config.channel_model = LinkChannelModel::Awgn;
        config.snr_db = f64::INFINITY;
        config.frame_size = 15;
        config.random_seed = 31;

        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.statistics_archive.ber(), 0.0);
        assert_eq!(result.statistics_archive.fer(), 0.0);
        assert_eq!(result.statistics_archive.code_rate, 1.0 / 3.0);
        assert_eq!(result.replay_record.coding_pad_bits, 0);
    }

    #[test]
    fn test_exact_awgn_convolutional_path_has_zero_bit_errors() {
        let config = convolutional_config();
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.statistics_archive.ber(), 0.0);
        assert_eq!(result.statistics_archive.fer(), 0.0);
        assert_eq!(result.statistics_archive.total_source_bits, 96);
        assert_eq!(result.statistics_archive.total_encoded_bits, 192);
        assert_eq!(result.statistics_archive.code_rate, 0.5);
        assert!(result.statistics_archive.measured_snr_db.is_infinite());
    }

    #[test]
    fn test_fixed_alias_link_exact_awgn_has_zero_bit_errors() {
        let config = fixed_alias_config();
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.statistics_archive.ber(), 0.0);
        assert_eq!(result.statistics_archive.fer(), 0.0);
        assert_eq!(result.statistics_archive.bits_per_symbol, 4);
        assert_eq!(result.statistics_archive.total_encoded_bits, 84);
        assert_eq!(result.statistics_archive.total_symbols, 22);
        assert_eq!(result.statistics_archive.code_rate, 4.0 / 7.0);
        assert_eq!(result.statistics_archive.modulation, LinkModulation::Qam16);
        assert_eq!(
            result.statistics_archive.coding_scheme,
            LinkCodingScheme::Hamming74
        );
        assert!(result.statistics_archive.measured_snr_db.is_infinite());
    }

    #[test]
    fn test_generic_psk_link_exact_awgn_has_zero_bit_errors() {
        let config = generic_psk_config();
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.statistics_archive.bits_per_symbol, 3);
        assert_eq!(result.statistics_archive.total_symbols, 24);
        assert!(result.statistics_archive.measured_snr_db.is_infinite());
    }

    #[test]
    fn test_generic_qam_hamming_link_uses_schema_backed_orders() {
        let config = generic_qam_hamming_config();
        let payload = config.to_dict();
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(
            payload.get("qam_order").and_then(LinkValue::as_u64),
            Some(64)
        );
        assert_eq!(
            payload.get("hamming_r").and_then(LinkValue::as_u64),
            Some(4)
        );
        assert_eq!(
            payload.get("modulation").and_then(LinkValue::as_str),
            Some("qam")
        );
        assert_eq!(
            payload.get("coding_scheme").and_then(LinkValue::as_str),
            Some("hamming")
        );
        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.statistics_archive.bits_per_symbol, 6);
        assert_eq!(result.statistics_archive.total_encoded_bits, 60);
        assert!((result.statistics_archive.code_rate - (11.0 / 15.0)).abs() < 1.0e-12);
    }

    #[test]
    fn test_polar_link_exact_awgn_has_zero_bit_errors() {
        let config = polar_config();
        let payload = config.to_dict();
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(
            payload.get("coding_scheme").and_then(LinkValue::as_str),
            Some("polar")
        );
        assert_eq!(
            payload
                .get("polar_codeword_length")
                .and_then(LinkValue::as_u64),
            Some(16)
        );
        assert_eq!(
            payload.get("polar_info_length").and_then(LinkValue::as_u64),
            Some(8)
        );
        assert_eq!(
            payload.get("polar_decoder").and_then(LinkValue::as_str),
            Some("scl")
        );
        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.statistics_archive.ber(), 0.0);
        assert_eq!(result.statistics_archive.fer(), 0.0);
        assert_eq!(result.statistics_archive.total_encoded_bits, 192);
        assert_eq!(result.statistics_archive.code_rate, 0.5);
        assert!(result.statistics_archive.measured_snr_db.is_infinite());
    }

    #[test]
    fn test_polar_link_tracks_frame_padding_and_accepts_sc_decoder() {
        let mut config = polar_config();
        config.scenario_name = "exact_awgn_polar_padded".to_string();
        config.num_bits = 36;
        config.frame_size = 18;
        config.polar_decoder = LinkPolarDecoder::Sc;
        let result = simulate_link(&config, None, None).unwrap();

        assert_eq!(result.statistics_archive.bit_errors, 0);
        assert_eq!(result.replay_record.coding_pad_bits, 6);
        assert_eq!(result.statistics_archive.total_encoded_bits, 96);
    }

    #[test]
    fn test_fixed_alias_variants_reject_conflicting_schema_parameters() {
        let mut config = fixed_alias_config();
        config.qam_order = 64;

        let err = CommunicationLinkSimulation::new(config).unwrap_err();
        assert_eq!(
            err,
            LinkSimulationError::InvalidConfig("qam_order must be 16 when modulation is Qam16")
        );

        let mut config = fixed_alias_config();
        config.hamming_r = 4;

        let err = CommunicationLinkSimulation::new(config).unwrap_err();
        assert_eq!(
            err,
            LinkSimulationError::InvalidConfig(
                "hamming_r must be 3 when coding_scheme is Hamming74"
            )
        );

        let mut polar_config = polar_config();
        polar_config.polar_info_length = 17;
        let err = CommunicationLinkSimulation::new(polar_config).unwrap_err();
        assert_eq!(
            err,
            LinkSimulationError::InvalidConfig(
                "polar_info_length must satisfy 0 < polar_info_length <= polar_codeword_length"
            )
        );
    }

    #[test]
    fn test_path_loss_reduces_effective_snr_without_collapsing_noise_floor() {
        let bits: Vec<u8> = std::iter::repeat([0u8, 1u8]).take(64).flatten().collect();

        let baseline = CommunicationLinkScenarioConfig {
            scenario_name: "path_loss_baseline".to_string(),
            modulation: LinkModulation::Bpsk,
            channel_model: LinkChannelModel::Awgn,
            coding_scheme: LinkCodingScheme::None,
            snr_db: 6.0,
            num_bits: bits.len(),
            frame_size: 32,
            random_seed: 17,
            qam_order: 16,
            psk_order: 8,
            hamming_r: 3,
            polar_codeword_length: DEFAULT_POLAR_CODEWORD_LENGTH,
            polar_info_length: DEFAULT_POLAR_INFO_LENGTH,
            polar_decoder: LinkPolarDecoder::Scl,
            polar_list_size: DEFAULT_POLAR_LIST_SIZE,
            repetition_factor: 3,
            trellis_constraint_length: DEFAULT_TRELLIS_CONSTRAINT_LENGTH,
            trellis_generators: DEFAULT_TRELLIS_GENERATORS.to_vec(),
            rician_k_factor: 5.0,
            path_loss_db: 0.0,
            replay_preview_bits: 16,
            replay_preview_symbols: 8,
        };
        let mut lossy = baseline.clone();
        lossy.scenario_name = "path_loss_extreme".to_string();
        lossy.path_loss_db = 300.0;

        let baseline_result = simulate_link(&baseline, Some(&bits), None).unwrap();
        let lossy_result = simulate_link(&lossy, Some(&bits), None).unwrap();

        assert!(
            baseline_result.statistics_archive.bit_errors
                < lossy_result.statistics_archive.bit_errors
        );
        assert!(lossy_result.statistics_archive.noise_power > 0.0);
        assert!(lossy_result.statistics_archive.measured_snr_db.is_finite());
        assert!(
            baseline_result.statistics_archive.measured_snr_db
                > lossy_result.statistics_archive.measured_snr_db + 20.0
        );
    }
}
