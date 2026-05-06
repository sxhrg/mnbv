//! HaLa numeric format bridge.
//!
//! This module keeps the lightweight array CSV/binary bridge and adds a
//! minimal formal text pack for the Topic 04 numeric foundation workflows.

use crate::float_model::{
    float_model_formal_objects, float_model_foundation_contract_json,
    float_model_result_object_pack_json, float_model_workspace_entry,
    float_model_workspace_entry_json, precision_family_declaration, ExceptionFlagRecordArchive,
    ExceptionTriggerEvidence, FpException, PrecisionFamily, ReferenceComparison,
    ReferenceComparisonArchive, RoundingMode, RoundingSnapshot,
};
use crate::interval::{Assertion, AssertionType, BoundEvidence, ContractionLog, Interval};
use crate::multiprecision::{DoubleDouble, Precision, PromotePolicy, Session, TrustedResult};
use std::collections::BTreeMap;
use std::time::{SystemTime, UNIX_EPOCH};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DataFormat {
    Csv,
    Binary,
    Text,
}

#[derive(Debug, Clone)]
pub struct ArrayData {
    pub data: Vec<f64>,
    pub rows: usize,
    pub cols: usize,
}

impl ArrayData {
    pub fn new_1d(data: Vec<f64>) -> Self {
        let n = data.len();
        Self {
            data,
            rows: n,
            cols: 1,
        }
    }

    pub fn new_2d(data: Vec<f64>, rows: usize, cols: usize) -> Self {
        Self { data, rows, cols }
    }

    pub fn get(&self, r: usize, c: usize) -> f64 {
        self.data[r * self.cols + c]
    }

    pub fn to_csv(&self) -> String {
        let mut s = String::new();
        for r in 0..self.rows {
            for c in 0..self.cols {
                if c > 0 {
                    s.push(',');
                }
                s.push_str(&format!("{:.15e}", self.get(r, c)));
            }
            s.push('\n');
        }
        s
    }

    pub fn from_csv(text: &str) -> Result<Self, &'static str> {
        let mut data = Vec::new();
        let mut rows = 0usize;
        let mut cols = 0usize;

        for line in text.lines() {
            let line = line.trim();
            if line.is_empty() {
                continue;
            }
            let vals: Vec<f64> = line
                .split(',')
                .map(str::trim)
                .map(|s| s.parse::<f64>().map_err(|_| "invalid number"))
                .collect::<Result<Vec<_>, _>>()?;
            if rows == 0 {
                cols = vals.len();
            } else if vals.len() != cols {
                return Err("inconsistent column count");
            }
            data.extend(vals);
            rows += 1;
        }

        if rows == 0 {
            return Err("empty data");
        }

        Ok(Self { data, rows, cols })
    }

    pub fn to_text(&self) -> String {
        format!("# {}x{}\n{}", self.rows, self.cols, self.to_csv())
    }

    pub fn to_bytes(&self) -> Vec<u8> {
        let mut buf = Vec::with_capacity(16 + self.data.len() * 8);
        buf.extend(&(self.rows as u64).to_le_bytes());
        buf.extend(&(self.cols as u64).to_le_bytes());
        for &v in &self.data {
            buf.extend(&v.to_le_bytes());
        }
        buf
    }

    pub fn from_bytes(buf: &[u8]) -> Result<Self, &'static str> {
        if buf.len() < 16 {
            return Err("buffer too small");
        }
        let rows = u64::from_le_bytes(buf[0..8].try_into().map_err(|_| "bad row header")?) as usize;
        let cols =
            u64::from_le_bytes(buf[8..16].try_into().map_err(|_| "bad col header")?) as usize;
        let expected = 16 + rows * cols * 8;
        if buf.len() < expected {
            return Err("buffer too small for data");
        }

        let mut data = Vec::with_capacity(rows * cols);
        for i in 0..rows * cols {
            let off = 16 + i * 8;
            data.push(f64::from_le_bytes(
                buf[off..off + 8].try_into().map_err(|_| "bad payload")?,
            ));
        }
        Ok(Self { data, rows, cols })
    }
}

#[derive(Debug, Clone)]
pub struct IntervalFoundationPack {
    pub schema_version: u32,
    pub pack_id: String,
    pub version_tag: String,
    pub asset_bundle: String,
    pub encoding: String,
    pub label: String,
    pub created_at_ns: u64,
    pub interval: Interval,
    pub bound_evidence: BoundEvidence,
    pub contraction_log: ContractionLog,
    pub assertion: Assertion,
}

impl IntervalFoundationPack {
    pub const SCHEMA_VERSION: u32 = 1;
    pub const PACK_ID: &'static str = "interval_result_object_pack";
    pub const VERSION_TAG: &'static str = "hala.numeric.interval.foundation.v1";
    pub const ASSET_BUNDLE: &'static str = "project_package.interval_foundation";
    pub const ENCODING: &'static str = "utf-8";

    pub fn foundation_freeze(
        label: impl Into<String>,
        interval: Interval,
        bound_evidence: BoundEvidence,
        contraction_log: ContractionLog,
        assertion: Assertion,
    ) -> Result<Self, &'static str> {
        let pack = Self {
            schema_version: Self::SCHEMA_VERSION,
            pack_id: Self::PACK_ID.to_string(),
            version_tag: Self::VERSION_TAG.to_string(),
            asset_bundle: Self::ASSET_BUNDLE.to_string(),
            encoding: Self::ENCODING.to_string(),
            label: label.into(),
            created_at_ns: s_now_ns(),
            interval,
            bound_evidence,
            contraction_log,
            assertion,
        };
        pack.validate()?;
        Ok(pack)
    }

    pub fn to_text(&self) -> Result<String, &'static str> {
        self.validate()?;

        let mut out = String::new();
        out.push_str("# HaLa interval foundation pack\n");
        s_push_line(&mut out, "pack_id", &self.pack_id);
        s_push_line(&mut out, "schema_version", &self.schema_version.to_string());
        s_push_line(&mut out, "version_tag", &self.version_tag);
        s_push_line(&mut out, "asset_bundle", &self.asset_bundle);
        s_push_line(&mut out, "encoding", &self.encoding);
        s_push_line(&mut out, "label", &self.label);
        s_push_line(&mut out, "created_at_ns", &self.created_at_ns.to_string());

        s_push_line(&mut out, "interval.lo", &s_f64(self.interval.lo));
        s_push_line(&mut out, "interval.hi", &s_f64(self.interval.hi));

        s_push_line(
            &mut out,
            "evidence.interval.lo",
            &s_f64(self.bound_evidence.interval.lo),
        );
        s_push_line(
            &mut out,
            "evidence.interval.hi",
            &s_f64(self.bound_evidence.interval.hi),
        );
        s_push_line(
            &mut out,
            "evidence.width",
            &s_f64(self.bound_evidence.width),
        );
        s_push_line(
            &mut out,
            "evidence.midpoint",
            &s_f64(self.bound_evidence.midpoint),
        );
        s_push_line(
            &mut out,
            "evidence.radius",
            &s_f64(self.bound_evidence.radius),
        );
        s_push_line(
            &mut out,
            "evidence.relative_width",
            &s_f64(self.bound_evidence.relative_width),
        );
        s_push_line(&mut out, "evidence.source", &self.bound_evidence.source);

        s_push_line(
            &mut out,
            "contraction.count",
            &self.contraction_log.items.len().to_string(),
        );
        for (index, item) in self.contraction_log.items.iter().enumerate() {
            s_push_line(
                &mut out,
                &format!("contraction.{index}.before.lo"),
                &s_f64(item.before.lo),
            );
            s_push_line(
                &mut out,
                &format!("contraction.{index}.before.hi"),
                &s_f64(item.before.hi),
            );
            s_push_line(
                &mut out,
                &format!("contraction.{index}.after.lo"),
                &s_f64(item.after.lo),
            );
            s_push_line(
                &mut out,
                &format!("contraction.{index}.after.hi"),
                &s_f64(item.after.hi),
            );
            s_push_line(
                &mut out,
                &format!("contraction.{index}.ratio"),
                &s_f64(item.contraction_ratio),
            );
            s_push_line(
                &mut out,
                &format!("contraction.{index}.method"),
                &item.method,
            );
            s_push_line(
                &mut out,
                &format!("contraction.{index}.iteration"),
                &item.iteration.to_string(),
            );
        }

        s_push_line(
            &mut out,
            "assert.type",
            s_assertion_type_name(self.assertion.assert_type),
        );
        s_push_line(
            &mut out,
            "assert.interval.lo",
            &s_f64(self.assertion.interval.lo),
        );
        s_push_line(
            &mut out,
            "assert.interval.hi",
            &s_f64(self.assertion.interval.hi),
        );
        s_push_line(
            &mut out,
            "assert.test_value",
            &s_f64(self.assertion.test_value),
        );
        s_push_line(
            &mut out,
            "assert.threshold",
            &s_f64(self.assertion.threshold),
        );
        s_push_line(
            &mut out,
            "assert.passed",
            if self.assertion.passed { "1" } else { "0" },
        );
        s_push_line(&mut out, "assert.description", &self.assertion.description);

        Ok(out)
    }

    pub fn from_text(text: &str) -> Result<Self, &'static str> {
        let map = s_parse_text_map(text)?;

        let schema_version = s_parse_required_u32(&map, "schema_version")?;
        let pack_id = s_required_string(&map, "pack_id")?;
        let version_tag = s_required_string(&map, "version_tag")?;
        let asset_bundle = s_required_string(&map, "asset_bundle")?;
        let encoding = s_required_string(&map, "encoding")?;
        let label = s_required_string(&map, "label")?;
        let created_at_ns = s_parse_required_u64(&map, "created_at_ns")?;

        let interval = Interval::from_bounds(
            s_parse_required_f64(&map, "interval.lo")?,
            s_parse_required_f64(&map, "interval.hi")?,
        );

        let bound_evidence = BoundEvidence {
            interval: Interval::from_bounds(
                s_parse_required_f64(&map, "evidence.interval.lo")?,
                s_parse_required_f64(&map, "evidence.interval.hi")?,
            ),
            width: s_parse_required_f64(&map, "evidence.width")?,
            midpoint: s_parse_required_f64(&map, "evidence.midpoint")?,
            radius: s_parse_required_f64(&map, "evidence.radius")?,
            relative_width: s_parse_required_f64(&map, "evidence.relative_width")?,
            source: s_required_string(&map, "evidence.source")?,
        };

        let contraction_count = s_parse_required_usize(&map, "contraction.count")?;
        let mut contraction_log = ContractionLog::new();
        for index in 0..contraction_count {
            let before = Interval::from_bounds(
                s_parse_required_f64(&map, &format!("contraction.{index}.before.lo"))?,
                s_parse_required_f64(&map, &format!("contraction.{index}.before.hi"))?,
            );
            let after = Interval::from_bounds(
                s_parse_required_f64(&map, &format!("contraction.{index}.after.lo"))?,
                s_parse_required_f64(&map, &format!("contraction.{index}.after.hi"))?,
            );
            contraction_log
                .items
                .push(crate::interval::ContractionRecord {
                    before,
                    after,
                    contraction_ratio: s_parse_required_f64(
                        &map,
                        &format!("contraction.{index}.ratio"),
                    )?,
                    method: s_required_string(&map, &format!("contraction.{index}.method"))?,
                    iteration: s_parse_required_u32(
                        &map,
                        &format!("contraction.{index}.iteration"),
                    )?,
                });
        }

        let assertion = Assertion {
            assert_type: s_parse_assertion_type(
                map.get("assert.type").ok_or("missing assert.type")?,
            )?,
            interval: Interval::from_bounds(
                s_parse_required_f64(&map, "assert.interval.lo")?,
                s_parse_required_f64(&map, "assert.interval.hi")?,
            ),
            test_value: s_parse_required_f64(&map, "assert.test_value")?,
            threshold: s_parse_required_f64(&map, "assert.threshold")?,
            passed: s_parse_required_bool01(&map, "assert.passed")?,
            description: s_required_string(&map, "assert.description")?,
        };

        let pack = Self {
            schema_version,
            pack_id,
            version_tag,
            asset_bundle,
            encoding,
            label,
            created_at_ns,
            interval,
            bound_evidence,
            contraction_log,
            assertion,
        };
        pack.validate()?;
        Ok(pack)
    }

    fn validate(&self) -> Result<(), &'static str> {
        if self.schema_version != Self::SCHEMA_VERSION {
            return Err("unexpected schema version");
        }
        if self.pack_id != Self::PACK_ID {
            return Err("unexpected pack id");
        }
        if self.version_tag != Self::VERSION_TAG {
            return Err("unexpected version tag");
        }
        if self.asset_bundle != Self::ASSET_BUNDLE {
            return Err("unexpected asset bundle");
        }
        if self.encoding != Self::ENCODING {
            return Err("unexpected encoding");
        }
        if self.label.trim().is_empty() {
            return Err("empty label");
        }
        if self.interval.classify() == crate::interval::IntervalClass::Invalid {
            return Err("invalid interval");
        }
        if self.bound_evidence.source.trim().is_empty() {
            return Err("empty evidence source");
        }
        if self.contraction_log.items.len() > 1 {
            return Err("foundation freeze only supports one contraction record");
        }
        for item in &self.contraction_log.items {
            if item.method.trim().is_empty() {
                return Err("empty contraction method");
            }
            if !item.contraction_ratio.is_finite() {
                return Err("invalid contraction ratio");
            }
        }
        if self.assertion.description.trim().is_empty() {
            return Err("empty assertion description");
        }
        Ok(())
    }
}

pub struct MultiprecisionFoundationPack {
    pub schema_version: u32,
    pub pack_id: String,
    pub version_tag: String,
    pub asset_bundle: String,
    pub encoding: String,
    pub unit: String,
    pub label: String,
    pub created_at_ns: u64,
    pub declared_precision: String,
    pub project_route: String,
    pub data_route: String,
    pub report_route: String,
    pub session: Session,
    pub trusted_result: TrustedResult,
}

impl MultiprecisionFoundationPack {
    pub const SCHEMA_VERSION: u32 = 1;
    pub const PACK_ID: &'static str = "multiprecision_result_object_pack";
    pub const VERSION_TAG: &'static str = "hala.numeric.multiprecision.foundation.v1";
    pub const ASSET_BUNDLE: &'static str = "project_package.multiprecision_foundation";
    pub const ENCODING: &'static str = "utf-8";
    pub const UNIT: &'static str = "dimensionless";
    pub const PROJECT_ROUTE: &'static str = "hala://project/numeric/multiprecision";
    pub const DATA_ROUTE: &'static str = "hala://data/numeric/multiprecision";
    pub const REPORT_ROUTE: &'static str = "hala://report/numeric/multiprecision";

    pub fn foundation_freeze(
        label: impl Into<String>,
        session: Session,
        trusted_result: TrustedResult,
    ) -> Result<Self, &'static str> {
        let pack = Self {
            schema_version: Self::SCHEMA_VERSION,
            pack_id: Self::PACK_ID.to_string(),
            version_tag: Self::VERSION_TAG.to_string(),
            asset_bundle: Self::ASSET_BUNDLE.to_string(),
            encoding: Self::ENCODING.to_string(),
            unit: Self::UNIT.to_string(),
            label: label.into(),
            created_at_ns: s_now_ns(),
            declared_precision: s_precision_name(session.active_prec).to_string(),
            project_route: Self::PROJECT_ROUTE.to_string(),
            data_route: Self::DATA_ROUTE.to_string(),
            report_route: Self::REPORT_ROUTE.to_string(),
            session,
            trusted_result,
        };
        pack.validate()?;
        Ok(pack)
    }

    pub fn to_text(&self) -> Result<String, &'static str> {
        self.validate()?;

        let mut out = String::new();
        out.push_str("# HaLa multiprecision foundation pack\n");
        s_push_line(&mut out, "pack_id", &self.pack_id);
        s_push_line(&mut out, "schema_version", &self.schema_version.to_string());
        s_push_line(&mut out, "version_tag", &self.version_tag);
        s_push_line(&mut out, "asset_bundle", &self.asset_bundle);
        s_push_line(&mut out, "encoding", &self.encoding);
        s_push_line(&mut out, "unit", &self.unit);
        s_push_line(&mut out, "label", &self.label);
        s_push_line(&mut out, "created_at_ns", &self.created_at_ns.to_string());
        s_push_line(&mut out, "declared_precision", &self.declared_precision);
        s_push_line(&mut out, "project_route", &self.project_route);
        s_push_line(&mut out, "data_route", &self.data_route);
        s_push_line(&mut out, "report_route", &self.report_route);

        s_push_line(
            &mut out,
            "session.active_prec",
            s_precision_name(self.session.active_prec),
        );
        s_push_line(
            &mut out,
            "session.operation_count",
            &self.session.operation_count.to_string(),
        );
        s_push_line(
            &mut out,
            "promote.policy",
            s_promote_policy_name(self.session.promote.policy),
        );
        s_push_line(
            &mut out,
            "promote.max_prec",
            s_precision_name(self.session.promote.max_prec),
        );
        s_push_line(
            &mut out,
            "promote.loss_threshold",
            &s_f64(self.session.promote.loss_threshold),
        );
        s_push_line(
            &mut out,
            "promote.condition_threshold",
            &s_f64(self.session.promote.condition_threshold),
        );
        s_push_line(
            &mut out,
            "promote.promotions_done",
            &self.session.promote.promotions.to_string(),
        );
        s_push_line(
            &mut out,
            "promote.demotions_done",
            &self.session.promote.demotions.to_string(),
        );
        s_push_line(
            &mut out,
            "trace.count",
            &self.session.trace.events.len().to_string(),
        );
        s_push_line(
            &mut out,
            "trace.current_prec",
            s_precision_name(self.session.trace.current),
        );
        for (index, event) in self.session.trace.events.iter().enumerate() {
            s_push_line(
                &mut out,
                &format!("trace.{index}.from"),
                s_precision_name(event.from),
            );
            s_push_line(
                &mut out,
                &format!("trace.{index}.to"),
                s_precision_name(event.to),
            );
            s_push_line(&mut out, &format!("trace.{index}.reason"), &event.reason);
        }

        s_push_line(
            &mut out,
            "trusted.value_f64",
            &s_f64(self.trusted_result.value_f64),
        );
        s_push_line(
            &mut out,
            "trusted.value_dd_hi",
            &s_f64(self.trusted_result.value_dd.hi),
        );
        s_push_line(
            &mut out,
            "trusted.value_dd_lo",
            &s_f64(self.trusted_result.value_dd.lo),
        );
        s_push_line(
            &mut out,
            "trusted.computed_at",
            s_precision_name(self.trusted_result.computed_at),
        );
        s_push_line(
            &mut out,
            "trusted.estimated_error",
            &s_f64(self.trusted_result.estimated_error),
        );
        s_push_line(
            &mut out,
            "trusted.reliable_digits",
            &self.trusted_result.reliable_digits.to_string(),
        );
        s_push_line(
            &mut out,
            "trusted.verified",
            if self.trusted_result.verified {
                "1"
            } else {
                "0"
            },
        );

        Ok(out)
    }

    pub fn from_text(text: &str) -> Result<Self, &'static str> {
        let map = s_parse_text_map(text)?;

        let active_prec = s_parse_precision(
            map.get("session.active_prec")
                .ok_or("missing session.active_prec")?,
        )?;
        let policy =
            s_parse_promote_policy(map.get("promote.policy").ok_or("missing promote.policy")?)?;
        let max_prec = s_parse_precision(
            map.get("promote.max_prec")
                .ok_or("missing promote.max_prec")?,
        )?;
        let mut session = Session::new(active_prec, policy);
        session.operation_count = s_parse_required_u32(&map, "session.operation_count")?;
        session.promote.max_prec = max_prec;
        session.promote.loss_threshold = s_parse_required_f64(&map, "promote.loss_threshold")?;
        session.promote.condition_threshold =
            s_parse_required_f64(&map, "promote.condition_threshold")?;
        session.promote.promotions = s_parse_required_u32(&map, "promote.promotions_done")?;
        session.promote.demotions = s_parse_required_u32(&map, "promote.demotions_done")?;
        session.trace.current = s_parse_precision(
            map.get("trace.current_prec")
                .ok_or("missing trace.current_prec")?,
        )?;

        let trace_count = s_parse_required_usize(&map, "trace.count")?;
        for index in 0..trace_count {
            session
                .trace
                .events
                .push(crate::multiprecision::SwitchEvent {
                    from: s_parse_precision(
                        map.get(&format!("trace.{index}.from"))
                            .ok_or("missing trace.from")?,
                    )?,
                    to: s_parse_precision(
                        map.get(&format!("trace.{index}.to"))
                            .ok_or("missing trace.to")?,
                    )?,
                    reason: s_required_string(&map, &format!("trace.{index}.reason"))?,
                });
        }

        let trusted_result = TrustedResult {
            value_f64: s_parse_required_f64(&map, "trusted.value_f64")?,
            value_dd: DoubleDouble::from_parts(
                s_parse_required_f64(&map, "trusted.value_dd_hi")?,
                s_parse_required_f64(&map, "trusted.value_dd_lo")?,
            ),
            computed_at: s_parse_precision(
                map.get("trusted.computed_at")
                    .ok_or("missing trusted.computed_at")?,
            )?,
            estimated_error: s_parse_required_f64(&map, "trusted.estimated_error")?,
            reliable_digits: map
                .get("trusted.reliable_digits")
                .ok_or("missing trusted.reliable_digits")?
                .parse::<i32>()
                .map_err(|_| "invalid reliable digits")?,
            verified: s_parse_required_bool01(&map, "trusted.verified")?,
        };

        let pack = Self {
            schema_version: s_parse_required_u32(&map, "schema_version")?,
            pack_id: s_required_string(&map, "pack_id")?,
            version_tag: s_required_string(&map, "version_tag")?,
            asset_bundle: s_required_string(&map, "asset_bundle")?,
            encoding: s_required_string(&map, "encoding")?,
            unit: s_required_string(&map, "unit")?,
            label: s_required_string(&map, "label")?,
            created_at_ns: s_parse_required_u64(&map, "created_at_ns")?,
            declared_precision: s_required_string(&map, "declared_precision")?,
            project_route: s_required_string(&map, "project_route")?,
            data_route: s_required_string(&map, "data_route")?,
            report_route: s_required_string(&map, "report_route")?,
            session,
            trusted_result,
        };
        pack.validate()?;
        Ok(pack)
    }

    fn validate(&self) -> Result<(), &'static str> {
        if self.schema_version != Self::SCHEMA_VERSION {
            return Err("unexpected schema version");
        }
        if self.pack_id != Self::PACK_ID {
            return Err("unexpected pack id");
        }
        if self.version_tag != Self::VERSION_TAG {
            return Err("unexpected version tag");
        }
        if self.asset_bundle != Self::ASSET_BUNDLE {
            return Err("unexpected asset bundle");
        }
        if self.encoding != Self::ENCODING {
            return Err("unexpected encoding");
        }
        if self.unit != Self::UNIT {
            return Err("unexpected unit");
        }
        if self.label.trim().is_empty() {
            return Err("empty label");
        }
        if self.created_at_ns == 0 {
            return Err("missing timestamp");
        }
        if self.project_route != Self::PROJECT_ROUTE
            || self.data_route != Self::DATA_ROUTE
            || self.report_route != Self::REPORT_ROUTE
        {
            return Err("unexpected routes");
        }
        if self.declared_precision != s_precision_name(self.session.active_prec) {
            return Err("declared precision drift");
        }
        if self.session.trace.current != self.session.active_prec {
            return Err("trace current precision drift");
        }
        for event in &self.session.trace.events {
            if event.reason.trim().is_empty() {
                return Err("empty trace reason");
            }
        }
        if self.session.promote.loss_threshold < 0.0
            || self.session.promote.condition_threshold < 0.0
        {
            return Err("invalid thresholds");
        }
        if self.trusted_result.reliable_digits < 0 {
            return Err("invalid reliable digits");
        }
        if !self.trusted_result.estimated_error.is_finite() {
            return Err("invalid estimated error");
        }
        Ok(())
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct FloatModelExceptionEvidencePack {
    pub trigger_count: u64,
    pub first_trigger_value: Option<f64>,
    pub last_trigger_value: Option<f64>,
    pub first_trigger_location: Option<String>,
    pub first_trigger_ns: u64,
    pub last_trigger_ns: u64,
}

impl FloatModelExceptionEvidencePack {
    fn from_source(source: &ExceptionTriggerEvidence) -> Self {
        Self {
            trigger_count: source.trigger_count,
            first_trigger_value: source.first_trigger_value,
            last_trigger_value: source.last_trigger_value,
            first_trigger_location: source.first_trigger_location.map(str::to_string),
            first_trigger_ns: source.first_trigger_ns,
            last_trigger_ns: source.last_trigger_ns,
        }
    }

    fn write_text(&self, out: &mut String, prefix: &str) {
        s_push_line(
            out,
            &format!("{prefix}.trigger_count"),
            &self.trigger_count.to_string(),
        );
        s_push_optional_f64_line(
            out,
            &format!("{prefix}.first_trigger_value"),
            self.first_trigger_value,
        );
        s_push_optional_f64_line(
            out,
            &format!("{prefix}.last_trigger_value"),
            self.last_trigger_value,
        );
        s_push_optional_string_line(
            out,
            &format!("{prefix}.first_trigger_location"),
            self.first_trigger_location.as_deref(),
        );
        s_push_line(
            out,
            &format!("{prefix}.first_trigger_ns"),
            &self.first_trigger_ns.to_string(),
        );
        s_push_line(
            out,
            &format!("{prefix}.last_trigger_ns"),
            &self.last_trigger_ns.to_string(),
        );
    }

    fn read_text(map: &BTreeMap<String, String>, prefix: &str) -> Result<Self, &'static str> {
        Ok(Self {
            trigger_count: s_parse_required_u64(map, &format!("{prefix}.trigger_count"))?,
            first_trigger_value: s_parse_optional_f64(
                map,
                &format!("{prefix}.first_trigger_value"),
            )?,
            last_trigger_value: s_parse_optional_f64(map, &format!("{prefix}.last_trigger_value"))?,
            first_trigger_location: s_parse_optional_string(
                map,
                &format!("{prefix}.first_trigger_location"),
            )?,
            first_trigger_ns: s_parse_required_u64(map, &format!("{prefix}.first_trigger_ns"))?,
            last_trigger_ns: s_parse_required_u64(map, &format!("{prefix}.last_trigger_ns"))?,
        })
    }

    fn validate(&self) -> Result<(), &'static str> {
        let has_evidence = self.trigger_count > 0;
        if has_evidence {
            if self.first_trigger_value.is_none() || self.last_trigger_value.is_none() {
                return Err("missing exception trigger values");
            }
            if self
                .first_trigger_location
                .as_deref()
                .map(str::trim)
                .filter(|location| !location.is_empty())
                .is_none()
            {
                return Err("missing exception trigger location");
            }
            if self.first_trigger_ns == 0 || self.last_trigger_ns == 0 {
                return Err("missing exception trigger timestamps");
            }
            if self.last_trigger_ns < self.first_trigger_ns {
                return Err("exception timestamps out of order");
            }
        } else if self.first_trigger_value.is_some()
            || self.last_trigger_value.is_some()
            || self.first_trigger_location.is_some()
            || self.first_trigger_ns != 0
            || self.last_trigger_ns != 0
        {
            return Err("unexpected empty exception evidence payload");
        }
        Ok(())
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct FloatModelExceptionFlagArchivePack {
    pub object_id: String,
    pub asset_path: String,
    pub active_flags: Vec<FpException>,
    pub invalid: FloatModelExceptionEvidencePack,
    pub division_by_zero: FloatModelExceptionEvidencePack,
    pub overflow: FloatModelExceptionEvidencePack,
    pub underflow: FloatModelExceptionEvidencePack,
    pub inexact: FloatModelExceptionEvidencePack,
    pub diagnostic_tags: Vec<String>,
}

impl FloatModelExceptionFlagArchivePack {
    fn from_source(source: &ExceptionFlagRecordArchive) -> Self {
        Self {
            object_id: source.object_id.to_string(),
            asset_path: source.asset_path.to_string(),
            active_flags: source.active_flags.clone(),
            invalid: FloatModelExceptionEvidencePack::from_source(&source.invalid),
            division_by_zero: FloatModelExceptionEvidencePack::from_source(
                &source.division_by_zero,
            ),
            overflow: FloatModelExceptionEvidencePack::from_source(&source.overflow),
            underflow: FloatModelExceptionEvidencePack::from_source(&source.underflow),
            inexact: FloatModelExceptionEvidencePack::from_source(&source.inexact),
            diagnostic_tags: source
                .diagnostic_tags
                .iter()
                .map(|tag| (*tag).to_string())
                .collect(),
        }
    }

    fn write_text(&self, out: &mut String, prefix: &str) {
        s_push_line(out, &format!("{prefix}.object_id"), &self.object_id);
        s_push_line(out, &format!("{prefix}.asset_path"), &self.asset_path);
        s_push_line(
            out,
            &format!("{prefix}.active_flags.count"),
            &self.active_flags.len().to_string(),
        );
        for (index, flag) in self.active_flags.iter().enumerate() {
            s_push_line(
                out,
                &format!("{prefix}.active_flags.{index}"),
                s_fp_exception_name(*flag),
            );
        }
        self.invalid.write_text(out, &format!("{prefix}.invalid"));
        self.division_by_zero
            .write_text(out, &format!("{prefix}.division_by_zero"));
        self.overflow.write_text(out, &format!("{prefix}.overflow"));
        self.underflow
            .write_text(out, &format!("{prefix}.underflow"));
        self.inexact.write_text(out, &format!("{prefix}.inexact"));
        s_push_line(
            out,
            &format!("{prefix}.diagnostic_tags.count"),
            &self.diagnostic_tags.len().to_string(),
        );
        for (index, tag) in self.diagnostic_tags.iter().enumerate() {
            s_push_line(out, &format!("{prefix}.diagnostic_tags.{index}"), tag);
        }
    }

    fn read_text(map: &BTreeMap<String, String>, prefix: &str) -> Result<Self, &'static str> {
        let flag_count = s_parse_required_usize(map, &format!("{prefix}.active_flags.count"))?;
        let mut active_flags = Vec::with_capacity(flag_count);
        for index in 0..flag_count {
            active_flags.push(s_parse_fp_exception(
                map.get(&format!("{prefix}.active_flags.{index}"))
                    .ok_or("missing active flag")?,
            )?);
        }

        let tag_count = s_parse_required_usize(map, &format!("{prefix}.diagnostic_tags.count"))?;
        let mut diagnostic_tags = Vec::with_capacity(tag_count);
        for index in 0..tag_count {
            diagnostic_tags.push(s_required_string(
                map,
                &format!("{prefix}.diagnostic_tags.{index}"),
            )?);
        }

        Ok(Self {
            object_id: s_required_string(map, &format!("{prefix}.object_id"))?,
            asset_path: s_required_string(map, &format!("{prefix}.asset_path"))?,
            active_flags,
            invalid: FloatModelExceptionEvidencePack::read_text(map, &format!("{prefix}.invalid"))?,
            division_by_zero: FloatModelExceptionEvidencePack::read_text(
                map,
                &format!("{prefix}.division_by_zero"),
            )?,
            overflow: FloatModelExceptionEvidencePack::read_text(
                map,
                &format!("{prefix}.overflow"),
            )?,
            underflow: FloatModelExceptionEvidencePack::read_text(
                map,
                &format!("{prefix}.underflow"),
            )?,
            inexact: FloatModelExceptionEvidencePack::read_text(map, &format!("{prefix}.inexact"))?,
            diagnostic_tags,
        })
    }

    fn validate(&self) -> Result<(), &'static str> {
        if self.object_id != FloatModelFoundationPack::EXCEPTION_FLAG_OBJECT_ID {
            return Err("unexpected exception object id");
        }
        if self.asset_path.trim().is_empty() {
            return Err("empty exception asset path");
        }
        if self.diagnostic_tags.is_empty() {
            return Err("missing exception diagnostic tags");
        }
        for tag in &self.diagnostic_tags {
            if tag.trim().is_empty() {
                return Err("empty exception diagnostic tag");
            }
        }
        for (index, flag) in self.active_flags.iter().enumerate() {
            if self.active_flags[..index].contains(flag) {
                return Err("duplicate active exception flag");
            }
        }

        self.invalid.validate()?;
        self.division_by_zero.validate()?;
        self.overflow.validate()?;
        self.underflow.validate()?;
        self.inexact.validate()?;

        for (flag, evidence) in [
            (FpException::Invalid, &self.invalid),
            (FpException::DivisionByZero, &self.division_by_zero),
            (FpException::Overflow, &self.overflow),
            (FpException::Underflow, &self.underflow),
            (FpException::Inexact, &self.inexact),
        ] {
            let is_active = self.active_flags.contains(&flag);
            let has_evidence = evidence.trigger_count > 0;
            if is_active != has_evidence {
                return Err("exception active flag drift");
            }
        }

        Ok(())
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct FloatModelReferenceArchivePack {
    pub object_id: String,
    pub asset_path: String,
    pub diagnostic_tags: Vec<String>,
    pub comparison: ReferenceComparison,
}

impl FloatModelReferenceArchivePack {
    fn from_source(source: &ReferenceComparisonArchive) -> Self {
        Self {
            object_id: source.object_id.to_string(),
            asset_path: source.asset_path.to_string(),
            diagnostic_tags: source
                .diagnostic_tags
                .iter()
                .map(|tag| (*tag).to_string())
                .collect(),
            comparison: source.comparison.clone(),
        }
    }

    fn write_text(&self, out: &mut String, prefix: &str) {
        s_push_line(out, &format!("{prefix}.object_id"), &self.object_id);
        s_push_line(out, &format!("{prefix}.asset_path"), &self.asset_path);
        s_push_line(
            out,
            &format!("{prefix}.diagnostic_tags.count"),
            &self.diagnostic_tags.len().to_string(),
        );
        for (index, tag) in self.diagnostic_tags.iter().enumerate() {
            s_push_line(out, &format!("{prefix}.diagnostic_tags.{index}"), tag);
        }
        s_push_line(
            out,
            &format!("{prefix}.comparison.computed"),
            &s_f64(self.comparison.computed),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.reference"),
            &s_f64(self.comparison.reference),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.absolute_error"),
            &s_f64(self.comparison.absolute_error),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.relative_error"),
            &s_f64(self.comparison.relative_error),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.ulp_error"),
            &self.comparison.ulp_error.to_string(),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.tolerance_abs"),
            &s_f64(self.comparison.tolerance_abs),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.tolerance_rel"),
            &s_f64(self.comparison.tolerance_rel),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.tolerance_ulp"),
            &self.comparison.tolerance_ulp.to_string(),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.within_abs_tol"),
            s_bool01(self.comparison.within_abs_tol),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.within_rel_tol"),
            s_bool01(self.comparison.within_rel_tol),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.within_ulp_tol"),
            s_bool01(self.comparison.within_ulp_tol),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.both_nan"),
            s_bool01(self.comparison.both_nan),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.both_inf"),
            s_bool01(self.comparison.both_inf),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.passed"),
            s_bool01(self.comparison.passed),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.within_tolerance"),
            s_bool01(self.comparison.within_tolerance),
        );
        s_push_line(
            out,
            &format!("{prefix}.comparison.interpretation"),
            &self.comparison.interpretation,
        );
    }

    fn read_text(map: &BTreeMap<String, String>, prefix: &str) -> Result<Self, &'static str> {
        let tag_count = s_parse_required_usize(map, &format!("{prefix}.diagnostic_tags.count"))?;
        let mut diagnostic_tags = Vec::with_capacity(tag_count);
        for index in 0..tag_count {
            diagnostic_tags.push(s_required_string(
                map,
                &format!("{prefix}.diagnostic_tags.{index}"),
            )?);
        }

        Ok(Self {
            object_id: s_required_string(map, &format!("{prefix}.object_id"))?,
            asset_path: s_required_string(map, &format!("{prefix}.asset_path"))?,
            diagnostic_tags,
            comparison: ReferenceComparison {
                computed: s_parse_required_f64(map, &format!("{prefix}.comparison.computed"))?,
                reference: s_parse_required_f64(map, &format!("{prefix}.comparison.reference"))?,
                absolute_error: s_parse_required_f64(
                    map,
                    &format!("{prefix}.comparison.absolute_error"),
                )?,
                relative_error: s_parse_required_f64(
                    map,
                    &format!("{prefix}.comparison.relative_error"),
                )?,
                ulp_error: s_parse_required_u64(map, &format!("{prefix}.comparison.ulp_error"))?,
                tolerance_abs: s_parse_required_f64(
                    map,
                    &format!("{prefix}.comparison.tolerance_abs"),
                )?,
                tolerance_rel: s_parse_required_f64(
                    map,
                    &format!("{prefix}.comparison.tolerance_rel"),
                )?,
                tolerance_ulp: s_parse_required_u64(
                    map,
                    &format!("{prefix}.comparison.tolerance_ulp"),
                )?,
                within_abs_tol: s_parse_required_bool01(
                    map,
                    &format!("{prefix}.comparison.within_abs_tol"),
                )?,
                within_rel_tol: s_parse_required_bool01(
                    map,
                    &format!("{prefix}.comparison.within_rel_tol"),
                )?,
                within_ulp_tol: s_parse_required_bool01(
                    map,
                    &format!("{prefix}.comparison.within_ulp_tol"),
                )?,
                both_nan: s_parse_required_bool01(map, &format!("{prefix}.comparison.both_nan"))?,
                both_inf: s_parse_required_bool01(map, &format!("{prefix}.comparison.both_inf"))?,
                passed: s_parse_required_bool01(map, &format!("{prefix}.comparison.passed"))?,
                within_tolerance: s_parse_required_bool01(
                    map,
                    &format!("{prefix}.comparison.within_tolerance"),
                )?,
                interpretation: s_required_string(
                    map,
                    &format!("{prefix}.comparison.interpretation"),
                )?,
            },
        })
    }

    fn validate(&self) -> Result<(), &'static str> {
        if self.object_id != FloatModelFoundationPack::REFERENCE_COMPARISON_OBJECT_ID {
            return Err("unexpected reference comparison object id");
        }
        if self.asset_path.trim().is_empty() {
            return Err("empty reference comparison asset path");
        }
        if self.diagnostic_tags.is_empty() {
            return Err("missing reference comparison diagnostic tags");
        }
        for tag in &self.diagnostic_tags {
            if tag.trim().is_empty() {
                return Err("empty reference comparison diagnostic tag");
            }
        }
        if self.comparison.interpretation.trim().is_empty() {
            return Err("empty reference comparison interpretation");
        }
        if self.comparison.tolerance_abs < 0.0 || self.comparison.tolerance_rel < 0.0 {
            return Err("invalid comparison tolerance");
        }
        if self.comparison.passed != self.comparison.within_tolerance {
            return Err("comparison pass state drift");
        }
        if self.comparison.passed
            != (self.comparison.within_abs_tol
                && self.comparison.within_rel_tol
                && self.comparison.within_ulp_tol)
        {
            return Err("comparison gate state drift");
        }
        Ok(())
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct FloatModelFoundationPack {
    pub schema_version: u32,
    pub pack_id: String,
    pub version_tag: String,
    pub asset_bundle: String,
    pub encoding: String,
    pub unit: String,
    pub label: String,
    pub created_at_ns: u64,
    pub precision_family_object_id: String,
    pub rounding_mode_object_id: String,
    pub precision_family_project_route: String,
    pub rounding_mode_project_route: String,
    pub exception_flag_project_route: String,
    pub reference_comparison_project_route: String,
    pub precision_family: PrecisionFamily,
    pub rounding_snapshot: RoundingSnapshot,
    pub exception_flag_record: FloatModelExceptionFlagArchivePack,
    pub reference_comparison_archive: FloatModelReferenceArchivePack,
}

impl FloatModelFoundationPack {
    pub const SCHEMA_VERSION: u32 = 1;
    pub const PACK_ID: &'static str = "float_model_result_object_pack";
    pub const VERSION_TAG: &'static str = "hala.numeric.float_model.foundation.v1";
    pub const ASSET_BUNDLE: &'static str = "workspace_entry.numeric_float_model";
    pub const WORKSPACE_ENTRY_ID: &'static str = "workspace_entry.numeric_float_model";
    pub const ENCODING: &'static str = "utf-8";
    pub const UNIT: &'static str = "dimensionless";
    pub const PRECISION_FAMILY_OBJECT_ID: &'static str = "precision_family_declaration";
    pub const ROUNDING_MODE_OBJECT_ID: &'static str = "rounding_mode_snapshot";
    pub const EXCEPTION_FLAG_OBJECT_ID: &'static str = "exception_flag_record";
    pub const REFERENCE_COMPARISON_OBJECT_ID: &'static str = "reference_comparison_archive";
    pub const DESKTOP_PRECISION_FAMILY_ROUTE: &'static str =
        "hala://desktop/numeric/float-model/result-object/precision_family_declaration";
    pub const DESKTOP_ROUNDING_MODE_ROUTE: &'static str =
        "hala://desktop/numeric/float-model/result-object/rounding_mode_snapshot";
    pub const DESKTOP_EXCEPTION_FLAG_ROUTE: &'static str =
        "hala://desktop/numeric/float-model/result-object/exception_flag_record";
    pub const DESKTOP_REFERENCE_COMPARISON_ROUTE: &'static str =
        "hala://desktop/numeric/float-model/result-object/reference_comparison_archive";
    pub const SCHEDULER_PRECISION_FAMILY_ROUTE: &'static str =
        "hala://scheduler/numeric/float-model/diagnostic-batch/precision_family_declaration";
    pub const SCHEDULER_ROUNDING_MODE_ROUTE: &'static str =
        "hala://scheduler/numeric/float-model/diagnostic-batch/rounding_mode_snapshot";
    pub const SCHEDULER_EXCEPTION_FLAG_ROUTE: &'static str =
        "hala://scheduler/numeric/float-model/diagnostic-batch/exception_flag_record";
    pub const SCHEDULER_REFERENCE_COMPARISON_ROUTE: &'static str =
        "hala://scheduler/numeric/float-model/diagnostic-batch/reference_comparison_archive";
    pub const PROJECT_PRECISION_FAMILY_ROUTE: &'static str =
        "hala://project/numeric/float-model-assets/precision_family_declaration";
    pub const PROJECT_ROUNDING_MODE_ROUTE: &'static str =
        "hala://project/numeric/float-model-assets/rounding_mode_snapshot";
    pub const PROJECT_EXCEPTION_FLAG_ROUTE: &'static str =
        "hala://project/numeric/float-model-assets/exception_flag_record";
    pub const PROJECT_REFERENCE_COMPARISON_ROUTE: &'static str =
        "hala://project/numeric/float-model-assets/reference_comparison_archive";

    pub fn foundation_freeze(
        label: impl Into<String>,
        precision_family: PrecisionFamily,
        rounding_snapshot: RoundingSnapshot,
        exception_flag_record: ExceptionFlagRecordArchive,
        reference_comparison_archive: ReferenceComparisonArchive,
    ) -> Result<Self, &'static str> {
        let pack = Self {
            schema_version: Self::SCHEMA_VERSION,
            pack_id: Self::PACK_ID.to_string(),
            version_tag: Self::VERSION_TAG.to_string(),
            asset_bundle: Self::ASSET_BUNDLE.to_string(),
            encoding: Self::ENCODING.to_string(),
            unit: Self::UNIT.to_string(),
            label: label.into(),
            created_at_ns: s_now_ns(),
            precision_family_object_id: Self::PRECISION_FAMILY_OBJECT_ID.to_string(),
            rounding_mode_object_id: Self::ROUNDING_MODE_OBJECT_ID.to_string(),
            precision_family_project_route: Self::PROJECT_PRECISION_FAMILY_ROUTE.to_string(),
            rounding_mode_project_route: Self::PROJECT_ROUNDING_MODE_ROUTE.to_string(),
            exception_flag_project_route: Self::PROJECT_EXCEPTION_FLAG_ROUTE.to_string(),
            reference_comparison_project_route: Self::PROJECT_REFERENCE_COMPARISON_ROUTE
                .to_string(),
            precision_family,
            rounding_snapshot,
            exception_flag_record: FloatModelExceptionFlagArchivePack::from_source(
                &exception_flag_record,
            ),
            reference_comparison_archive: FloatModelReferenceArchivePack::from_source(
                &reference_comparison_archive,
            ),
        };
        pack.validate()?;
        Ok(pack)
    }

    pub fn to_text(&self) -> Result<String, &'static str> {
        self.validate()?;

        let mut out = String::new();
        out.push_str("# HaLa float_model foundation pack\n");
        s_push_line(&mut out, "pack_id", &self.pack_id);
        s_push_line(&mut out, "schema_version", &self.schema_version.to_string());
        s_push_line(&mut out, "version_tag", &self.version_tag);
        s_push_line(&mut out, "asset_bundle", &self.asset_bundle);
        s_push_line(&mut out, "encoding", &self.encoding);
        s_push_line(&mut out, "unit", &self.unit);
        s_push_line(&mut out, "label", &self.label);
        s_push_line(&mut out, "created_at_ns", &self.created_at_ns.to_string());

        s_push_line(
            &mut out,
            "precision.object_id",
            &self.precision_family_object_id,
        );
        s_push_line(
            &mut out,
            "precision.project_route",
            &self.precision_family_project_route,
        );
        s_push_line(&mut out, "precision.name", self.precision_family.name);
        s_push_line(
            &mut out,
            "precision.total_bits",
            &self.precision_family.total_bits.to_string(),
        );
        s_push_line(
            &mut out,
            "precision.mantissa_bits",
            &self.precision_family.mantissa_bits.to_string(),
        );
        s_push_line(
            &mut out,
            "precision.exponent_bits",
            &self.precision_family.exponent_bits.to_string(),
        );
        s_push_line(
            &mut out,
            "precision.exponent_bias",
            &self.precision_family.exponent_bias.to_string(),
        );
        s_push_line(
            &mut out,
            "precision.epsilon",
            &s_f64(self.precision_family.epsilon),
        );
        s_push_line(
            &mut out,
            "precision.min_positive",
            &s_f64(self.precision_family.min_positive),
        );
        s_push_line(
            &mut out,
            "precision.min_normal",
            &s_f64(self.precision_family.min_normal),
        );
        s_push_line(
            &mut out,
            "precision.max_finite",
            &s_f64(self.precision_family.max_finite),
        );
        s_push_line(
            &mut out,
            "precision.radix",
            &self.precision_family.radix.to_string(),
        );
        s_push_line(
            &mut out,
            "precision.proxy_declaration",
            s_bool01(self.precision_family.proxy_declaration),
        );

        s_push_line(
            &mut out,
            "rounding.object_id",
            &self.rounding_mode_object_id,
        );
        s_push_line(
            &mut out,
            "rounding.project_route",
            &self.rounding_mode_project_route,
        );
        s_push_line(
            &mut out,
            "rounding.current_mode",
            s_rounding_mode_name(self.rounding_snapshot.current_mode),
        );
        s_push_line(
            &mut out,
            "rounding.previous_mode",
            s_rounding_mode_name(self.rounding_snapshot.previous_mode),
        );
        s_push_line(
            &mut out,
            "rounding.timestamp_ns",
            &self.rounding_snapshot.timestamp_ns.to_string(),
        );
        s_push_line(
            &mut out,
            "rounding.switch_count",
            &self.rounding_snapshot.switch_count.to_string(),
        );
        s_push_line(
            &mut out,
            "rounding.thread_local",
            s_bool01(self.rounding_snapshot.thread_local),
        );

        s_push_line(
            &mut out,
            "exception.project_route",
            &self.exception_flag_project_route,
        );
        self.exception_flag_record
            .write_text(&mut out, "exception.archive");

        s_push_line(
            &mut out,
            "reference.project_route",
            &self.reference_comparison_project_route,
        );
        self.reference_comparison_archive
            .write_text(&mut out, "reference.archive");

        Ok(out)
    }
}

impl FloatModelFoundationPack {
    pub fn from_text(text: &str) -> Result<Self, &'static str> {
        let map = s_parse_text_map(text)?;
        let family_name = s_required_string(&map, "precision.name")?;
        let precision_family = *precision_family_declaration(&family_name)
            .ok_or("unknown precision family declaration")?;

        let pack = Self {
            schema_version: s_parse_required_u32(&map, "schema_version")?,
            pack_id: s_required_string(&map, "pack_id")?,
            version_tag: s_required_string(&map, "version_tag")?,
            asset_bundle: s_required_string(&map, "asset_bundle")?,
            encoding: s_required_string(&map, "encoding")?,
            unit: s_required_string(&map, "unit")?,
            label: s_required_string(&map, "label")?,
            created_at_ns: s_parse_required_u64(&map, "created_at_ns")?,
            precision_family_object_id: s_required_string(&map, "precision.object_id")?,
            rounding_mode_object_id: s_required_string(&map, "rounding.object_id")?,
            precision_family_project_route: s_required_string(&map, "precision.project_route")?,
            rounding_mode_project_route: s_required_string(&map, "rounding.project_route")?,
            exception_flag_project_route: s_required_string(&map, "exception.project_route")?,
            reference_comparison_project_route: s_required_string(&map, "reference.project_route")?,
            precision_family,
            rounding_snapshot: RoundingSnapshot {
                current_mode: s_parse_rounding_mode(
                    map.get("rounding.current_mode")
                        .ok_or("missing rounding.current_mode")?,
                )?,
                previous_mode: s_parse_rounding_mode(
                    map.get("rounding.previous_mode")
                        .ok_or("missing rounding.previous_mode")?,
                )?,
                timestamp_ns: s_parse_required_u64(&map, "rounding.timestamp_ns")?,
                switch_count: s_parse_required_u64(&map, "rounding.switch_count")?,
                thread_local: s_parse_required_bool01(&map, "rounding.thread_local")?,
            },
            exception_flag_record: FloatModelExceptionFlagArchivePack::read_text(
                &map,
                "exception.archive",
            )?,
            reference_comparison_archive: FloatModelReferenceArchivePack::read_text(
                &map,
                "reference.archive",
            )?,
        };

        if s_parse_required_u32(&map, "precision.total_bits")? != pack.precision_family.total_bits
            || s_parse_required_u32(&map, "precision.mantissa_bits")?
                != pack.precision_family.mantissa_bits
            || s_parse_required_u32(&map, "precision.exponent_bits")?
                != pack.precision_family.exponent_bits
            || s_parse_required_i32(&map, "precision.exponent_bias")?
                != pack.precision_family.exponent_bias
            || !s_f64_matches(
                s_parse_required_f64(&map, "precision.epsilon")?,
                pack.precision_family.epsilon,
            )
            || !s_f64_matches(
                s_parse_required_f64(&map, "precision.min_positive")?,
                pack.precision_family.min_positive,
            )
            || !s_f64_matches(
                s_parse_required_f64(&map, "precision.min_normal")?,
                pack.precision_family.min_normal,
            )
            || !s_f64_matches(
                s_parse_required_f64(&map, "precision.max_finite")?,
                pack.precision_family.max_finite,
            )
            || s_parse_required_u32(&map, "precision.radix")? != pack.precision_family.radix
            || s_parse_required_bool01(&map, "precision.proxy_declaration")?
                != pack.precision_family.proxy_declaration
        {
            return Err("precision family declaration drift");
        }

        pack.validate()?;
        Ok(pack)
    }

    pub fn validate(&self) -> Result<(), &'static str> {
        if self.schema_version != Self::SCHEMA_VERSION {
            return Err("unexpected schema version");
        }
        if self.pack_id != Self::PACK_ID {
            return Err("unexpected pack id");
        }
        if self.version_tag != Self::VERSION_TAG {
            return Err("unexpected version tag");
        }
        if self.asset_bundle != Self::ASSET_BUNDLE {
            return Err("unexpected asset bundle");
        }
        if self.encoding != Self::ENCODING {
            return Err("unexpected encoding");
        }
        if self.unit != Self::UNIT {
            return Err("unexpected unit");
        }
        if self.label.trim().is_empty() {
            return Err("empty label");
        }
        if self.created_at_ns == 0 {
            return Err("missing timestamp");
        }
        if self.precision_family_object_id != Self::PRECISION_FAMILY_OBJECT_ID {
            return Err("unexpected precision family object id");
        }
        if self.rounding_mode_object_id != Self::ROUNDING_MODE_OBJECT_ID {
            return Err("unexpected rounding mode object id");
        }
        if self.precision_family_project_route != Self::PROJECT_PRECISION_FAMILY_ROUTE
            || self.rounding_mode_project_route != Self::PROJECT_ROUNDING_MODE_ROUTE
            || self.exception_flag_project_route != Self::PROJECT_EXCEPTION_FLAG_ROUTE
            || self.reference_comparison_project_route != Self::PROJECT_REFERENCE_COMPARISON_ROUTE
        {
            return Err("unexpected float model project routes");
        }

        let workspace = float_model_workspace_entry();
        if workspace.entry_id != Self::WORKSPACE_ENTRY_ID {
            return Err("workspace entry contract drift");
        }

        let objects = float_model_formal_objects();
        if objects.len() != 4 {
            return Err("unexpected float model formal object count");
        }
        if objects[0].object_id != Self::PRECISION_FAMILY_OBJECT_ID
            || objects[1].object_id != Self::ROUNDING_MODE_OBJECT_ID
            || objects[2].object_id != Self::EXCEPTION_FLAG_OBJECT_ID
            || objects[3].object_id != Self::REFERENCE_COMPARISON_OBJECT_ID
        {
            return Err("float model formal object contract drift");
        }

        if !float_model_foundation_contract_json().contains(Self::VERSION_TAG) {
            return Err("version tag missing from float model contract asset");
        }
        if !float_model_result_object_pack_json().contains(Self::PACK_ID) {
            return Err("pack id missing from float model result asset");
        }
        if !float_model_workspace_entry_json().contains(Self::WORKSPACE_ENTRY_ID) {
            return Err("workspace entry id missing from workspace asset");
        }
        for route in [
            Self::DESKTOP_PRECISION_FAMILY_ROUTE,
            Self::DESKTOP_ROUNDING_MODE_ROUTE,
            Self::DESKTOP_EXCEPTION_FLAG_ROUTE,
            Self::DESKTOP_REFERENCE_COMPARISON_ROUTE,
            Self::SCHEDULER_PRECISION_FAMILY_ROUTE,
            Self::SCHEDULER_ROUNDING_MODE_ROUTE,
            Self::SCHEDULER_EXCEPTION_FLAG_ROUTE,
            Self::SCHEDULER_REFERENCE_COMPARISON_ROUTE,
            Self::PROJECT_PRECISION_FAMILY_ROUTE,
            Self::PROJECT_ROUNDING_MODE_ROUTE,
            Self::PROJECT_EXCEPTION_FLAG_ROUTE,
            Self::PROJECT_REFERENCE_COMPARISON_ROUTE,
        ] {
            if !float_model_workspace_entry_json().contains(route) {
                return Err("workspace route missing from workspace asset");
            }
        }

        let declared_family = *precision_family_declaration(self.precision_family.name)
            .ok_or("unknown precision family declaration")?;
        if self.precision_family != declared_family {
            return Err("precision family drift");
        }
        if self.rounding_snapshot.timestamp_ns == 0 {
            return Err("missing rounding snapshot timestamp");
        }
        if !self.rounding_snapshot.thread_local {
            return Err("rounding snapshot must remain thread local");
        }

        self.exception_flag_record.validate()?;
        if self.exception_flag_record.asset_path != objects[2].asset_path {
            return Err("exception asset path drift");
        }

        self.reference_comparison_archive.validate()?;
        if self.reference_comparison_archive.asset_path != objects[3].asset_path {
            return Err("reference comparison asset path drift");
        }

        Ok(())
    }
}

fn s_now_ns() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_nanos() as u64)
        .unwrap_or(0)
}

fn s_push_line(out: &mut String, key: &str, value: &str) {
    out.push_str(key);
    out.push_str(": ");
    out.push_str(value);
    out.push('\n');
}

fn s_f64(value: f64) -> String {
    format!("{value:.17e}")
}

fn s_bool01(value: bool) -> &'static str {
    if value {
        "1"
    } else {
        "0"
    }
}

fn s_push_optional_f64_line(out: &mut String, key: &str, value: Option<f64>) {
    match value {
        Some(value) => s_push_line(out, key, &s_f64(value)),
        None => s_push_line(out, key, "<none>"),
    }
}

fn s_push_optional_string_line(out: &mut String, key: &str, value: Option<&str>) {
    match value {
        Some(value) if !value.trim().is_empty() => s_push_line(out, key, value),
        _ => s_push_line(out, key, "<none>"),
    }
}

fn s_rounding_mode_name(mode: RoundingMode) -> &'static str {
    match mode {
        RoundingMode::NearestEven => "nearest_even",
        RoundingMode::TowardZero => "toward_zero",
        RoundingMode::TowardPosInf => "toward_pos_inf",
        RoundingMode::TowardNegInf => "toward_neg_inf",
        RoundingMode::NearestAway => "nearest_away",
    }
}

fn s_parse_rounding_mode(text: &str) -> Result<RoundingMode, &'static str> {
    match text.trim() {
        "nearest_even" => Ok(RoundingMode::NearestEven),
        "toward_zero" => Ok(RoundingMode::TowardZero),
        "toward_pos_inf" => Ok(RoundingMode::TowardPosInf),
        "toward_neg_inf" => Ok(RoundingMode::TowardNegInf),
        "nearest_away" => Ok(RoundingMode::NearestAway),
        _ => Err("invalid rounding mode"),
    }
}

fn s_fp_exception_name(exception: FpException) -> &'static str {
    exception.label()
}

fn s_parse_fp_exception(text: &str) -> Result<FpException, &'static str> {
    match text.trim() {
        "invalid" => Ok(FpException::Invalid),
        "division_by_zero" => Ok(FpException::DivisionByZero),
        "overflow" => Ok(FpException::Overflow),
        "underflow" => Ok(FpException::Underflow),
        "inexact" => Ok(FpException::Inexact),
        _ => Err("invalid fp exception"),
    }
}

fn s_f64_matches(lhs: f64, rhs: f64) -> bool {
    if lhs.is_nan() && rhs.is_nan() {
        return true;
    }
    lhs.to_bits() == rhs.to_bits()
}

fn s_assertion_type_name(kind: AssertionType) -> &'static str {
    match kind {
        AssertionType::Contains => "contains",
        AssertionType::Excludes => "excludes",
        AssertionType::Positive => "positive",
        AssertionType::Negative => "negative",
        AssertionType::Bounded => "bounded",
    }
}

fn s_precision_name(kind: Precision) -> &'static str {
    match kind {
        Precision::F64 => "F64",
        Precision::DD => "DD",
        Precision::QD => "QD",
        Precision::Arbitrary => "ARB",
    }
}

fn s_parse_precision(text: &str) -> Result<Precision, &'static str> {
    match text.trim() {
        "F64" => Ok(Precision::F64),
        "DD" => Ok(Precision::DD),
        "QD" => Ok(Precision::QD),
        "ARB" | "Arbitrary" => Ok(Precision::Arbitrary),
        _ => Err("invalid precision"),
    }
}

fn s_promote_policy_name(policy: PromotePolicy) -> &'static str {
    match policy {
        PromotePolicy::Never => "NEVER",
        PromotePolicy::OnLoss => "ON_LOSS",
        PromotePolicy::OnIllConditioned => "ON_ILL",
        PromotePolicy::Always => "ALWAYS",
    }
}

fn s_parse_promote_policy(text: &str) -> Result<PromotePolicy, &'static str> {
    match text.trim() {
        "NEVER" => Ok(PromotePolicy::Never),
        "ON_LOSS" => Ok(PromotePolicy::OnLoss),
        "ON_ILL" => Ok(PromotePolicy::OnIllConditioned),
        "ALWAYS" => Ok(PromotePolicy::Always),
        _ => Err("invalid promote policy"),
    }
}

fn s_parse_assertion_type(text: &str) -> Result<AssertionType, &'static str> {
    match text.trim() {
        "contains" => Ok(AssertionType::Contains),
        "excludes" => Ok(AssertionType::Excludes),
        "positive" => Ok(AssertionType::Positive),
        "negative" => Ok(AssertionType::Negative),
        "bounded" => Ok(AssertionType::Bounded),
        _ => Err("invalid assertion type"),
    }
}

fn s_parse_text_map(text: &str) -> Result<BTreeMap<String, String>, &'static str> {
    let mut map = BTreeMap::new();

    for raw_line in text.lines() {
        let line = raw_line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        let (key, value) = line.split_once(':').ok_or("invalid key-value line")?;
        let key = key.trim();
        let value = value.trim();
        if key.is_empty() {
            return Err("empty key");
        }
        if map.insert(key.to_string(), value.to_string()).is_some() {
            return Err("duplicate key");
        }
    }

    Ok(map)
}

fn s_required_string(map: &BTreeMap<String, String>, key: &str) -> Result<String, &'static str> {
    let value = map.get(key).ok_or("missing key")?;
    if value.trim().is_empty() {
        return Err("empty value");
    }
    Ok(value.clone())
}

fn s_parse_required_f64(map: &BTreeMap<String, String>, key: &str) -> Result<f64, &'static str> {
    map.get(key)
        .ok_or("missing key")?
        .parse::<f64>()
        .map_err(|_| "invalid float")
}

fn s_parse_required_u32(map: &BTreeMap<String, String>, key: &str) -> Result<u32, &'static str> {
    map.get(key)
        .ok_or("missing key")?
        .parse::<u32>()
        .map_err(|_| "invalid u32")
}

fn s_parse_required_i32(map: &BTreeMap<String, String>, key: &str) -> Result<i32, &'static str> {
    map.get(key)
        .ok_or("missing key")?
        .parse::<i32>()
        .map_err(|_| "invalid i32")
}

fn s_parse_required_u64(map: &BTreeMap<String, String>, key: &str) -> Result<u64, &'static str> {
    map.get(key)
        .ok_or("missing key")?
        .parse::<u64>()
        .map_err(|_| "invalid u64")
}

fn s_parse_required_usize(
    map: &BTreeMap<String, String>,
    key: &str,
) -> Result<usize, &'static str> {
    map.get(key)
        .ok_or("missing key")?
        .parse::<usize>()
        .map_err(|_| "invalid usize")
}

fn s_parse_required_bool01(
    map: &BTreeMap<String, String>,
    key: &str,
) -> Result<bool, &'static str> {
    match map.get(key).ok_or("missing key")?.trim() {
        "0" => Ok(false),
        "1" => Ok(true),
        _ => Err("invalid bool"),
    }
}

fn s_parse_optional_f64(
    map: &BTreeMap<String, String>,
    key: &str,
) -> Result<Option<f64>, &'static str> {
    match map.get(key).ok_or("missing key")?.trim() {
        "<none>" => Ok(None),
        value => value
            .parse::<f64>()
            .map(Some)
            .map_err(|_| "invalid optional float"),
    }
}

fn s_parse_optional_string(
    map: &BTreeMap<String, String>,
    key: &str,
) -> Result<Option<String>, &'static str> {
    match map.get(key).ok_or("missing key")?.trim() {
        "<none>" => Ok(None),
        value if value.is_empty() => Err("empty value"),
        value => Ok(Some(value.to_string())),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::float_model::{
        float_model_foundation_contract_json, float_model_result_object_pack_json,
        float_model_workspace_entry_json, precision_family_declaration,
        reference_compare_with_policy_f64, FloatEnvironment, RoundingMode,
    };
    use crate::multiprecision::{
        multiprecision_foundation_contract_json, multiprecision_project_engineering_package_json,
        multiprecision_result_object_pack_json, multiprecision_workspace_entry_json, DD_PI,
    };

    #[test]
    fn csv_roundtrip() {
        let a = ArrayData::new_2d(vec![1.0, 2.0, 3.0, 4.0], 2, 2);
        let csv = a.to_csv();
        let b = ArrayData::from_csv(&csv).unwrap();
        assert_eq!(b.rows, 2);
        assert_eq!(b.cols, 2);
        assert!((b.get(1, 1) - 4.0).abs() < 1e-10);
    }

    #[test]
    fn binary_roundtrip() {
        let a = ArrayData::new_1d(vec![3.14, 2.72, 1.41]);
        let bytes = a.to_bytes();
        let b = ArrayData::from_bytes(&bytes).unwrap();
        assert_eq!(b.rows, 3);
        assert!((b.data[0] - 3.14).abs() < 1e-15);
    }

    #[test]
    fn interval_foundation_pack_text_roundtrip() {
        let base = Interval::from_bounds(1.0, 2.0);
        let contracted = Interval::from_bounds(1.4, 1.45);
        let evidence = BoundEvidence::new(contracted, "interval_newton");
        let mut log = ContractionLog::new();
        log.record(base, contracted, "newton", 1);
        let assertion = Assertion::contains(contracted, 2.0_f64.sqrt(), "sqrt(2) remains enclosed");

        let pack = IntervalFoundationPack::foundation_freeze(
            "interactive_interval_tuning",
            contracted,
            evidence,
            log,
            assertion,
        )
        .unwrap();
        let text = pack.to_text().unwrap();
        let restored = IntervalFoundationPack::from_text(&text).unwrap();

        assert_eq!(
            restored.schema_version,
            IntervalFoundationPack::SCHEMA_VERSION
        );
        assert_eq!(restored.pack_id, IntervalFoundationPack::PACK_ID);
        assert_eq!(restored.version_tag, IntervalFoundationPack::VERSION_TAG);
        assert_eq!(restored.asset_bundle, IntervalFoundationPack::ASSET_BUNDLE);
        assert_eq!(restored.encoding, IntervalFoundationPack::ENCODING);
        assert_eq!(restored.label, "interactive_interval_tuning");
        assert!(restored.created_at_ns > 0);
        assert!((restored.interval.lo - contracted.lo).abs() < 1e-15);
        assert!((restored.interval.hi - contracted.hi).abs() < 1e-15);
        assert_eq!(restored.bound_evidence.source, "interval_newton");
        assert!((restored.bound_evidence.width - contracted.width()).abs() < 1e-15);
        assert_eq!(restored.contraction_log.items.len(), 1);
        assert_eq!(restored.contraction_log.items[0].method, "newton");
        assert_eq!(restored.contraction_log.items[0].iteration, 1);
        assert!(restored.contraction_log.items[0].contraction_ratio < 1.0);
        assert_eq!(restored.assertion.description, "sqrt(2) remains enclosed");
        assert_eq!(restored.assertion.assert_type, AssertionType::Contains);
        assert!(restored.assertion.passed);
    }

    #[test]
    fn interval_foundation_pack_rejects_invalid_text() {
        let invalid_pack = "\
pack_id: wrong_pack\n\
schema_version: 1\n\
version_tag: hala.numeric.interval.foundation.v1\n\
asset_bundle: project_package.interval_foundation\n\
encoding: utf-8\n\
label: broken\n\
created_at_ns: 1\n\
interval.lo: 1.0\n\
interval.hi: 2.0\n\
evidence.interval.lo: 1.0\n\
evidence.interval.hi: 2.0\n\
evidence.width: 1.0\n\
evidence.midpoint: 1.5\n\
evidence.radius: 0.5\n\
evidence.relative_width: 0.6666666666666666\n\
evidence.source: seed\n\
contraction.count: 0\n\
assert.type: contains\n\
assert.interval.lo: 1.0\n\
assert.interval.hi: 2.0\n\
assert.test_value: 1.5\n\
assert.threshold: 0.0\n\
assert.passed: 1\n\
assert.description: ok\n";
        assert!(IntervalFoundationPack::from_text(invalid_pack).is_err());

        let missing_contraction_field = "\
pack_id: interval_result_object_pack\n\
schema_version: 1\n\
version_tag: hala.numeric.interval.foundation.v1\n\
asset_bundle: project_package.interval_foundation\n\
encoding: utf-8\n\
label: broken\n\
created_at_ns: 1\n\
interval.lo: 1.0\n\
interval.hi: 2.0\n\
evidence.interval.lo: 1.0\n\
evidence.interval.hi: 2.0\n\
evidence.width: 1.0\n\
evidence.midpoint: 1.5\n\
evidence.radius: 0.5\n\
evidence.relative_width: 0.6666666666666666\n\
evidence.source: seed\n\
contraction.count: 1\n\
contraction.0.before.lo: 1.0\n\
contraction.0.before.hi: 2.0\n\
contraction.0.after.lo: 1.25\n\
contraction.0.after.hi: 1.5\n\
contraction.0.ratio: 0.25\n\
contraction.0.iteration: 1\n\
assert.type: contains\n\
assert.interval.lo: 1.25\n\
assert.interval.hi: 1.5\n\
assert.test_value: 1.4142135623730951\n\
assert.threshold: 0.0\n\
assert.passed: 1\n\
assert.description: ok\n";
        assert!(IntervalFoundationPack::from_text(missing_contraction_field).is_err());
    }

    #[test]
    fn multiprecision_foundation_pack_text_roundtrip() {
        let mut session = Session::new(Precision::F64, PromotePolicy::Always);
        assert_eq!(session.promote("loss_of_digits"), Precision::DD);
        assert_eq!(session.promote("ill_conditioned"), Precision::QD);
        assert_eq!(session.demote("stabilized"), Precision::DD);

        let mut trusted = TrustedResult::from_dd(DD_PI, 1e-20);
        trusted.verify(DD_PI);

        let pack = MultiprecisionFoundationPack::foundation_freeze(
            "enterprise_batch_precision_promotion",
            session,
            trusted,
        )
        .unwrap();
        let text = pack.to_text().unwrap();
        let restored = MultiprecisionFoundationPack::from_text(&text).unwrap();

        assert_eq!(
            restored.schema_version,
            MultiprecisionFoundationPack::SCHEMA_VERSION
        );
        assert_eq!(restored.pack_id, MultiprecisionFoundationPack::PACK_ID);
        assert_eq!(
            restored.version_tag,
            MultiprecisionFoundationPack::VERSION_TAG
        );
        assert_eq!(
            restored.asset_bundle,
            MultiprecisionFoundationPack::ASSET_BUNDLE
        );
        assert_eq!(restored.encoding, MultiprecisionFoundationPack::ENCODING);
        assert_eq!(restored.unit, MultiprecisionFoundationPack::UNIT);
        assert_eq!(restored.label, "enterprise_batch_precision_promotion");
        assert!(restored.created_at_ns > 0);
        assert_eq!(restored.declared_precision, "DD");
        assert_eq!(
            restored.project_route,
            MultiprecisionFoundationPack::PROJECT_ROUTE
        );
        assert_eq!(
            restored.data_route,
            MultiprecisionFoundationPack::DATA_ROUTE
        );
        assert_eq!(
            restored.report_route,
            MultiprecisionFoundationPack::REPORT_ROUTE
        );
        assert_eq!(restored.session.active_prec, Precision::DD);
        assert_eq!(restored.session.operation_count, 3);
        assert_eq!(restored.session.promote.policy, PromotePolicy::Always);
        assert_eq!(restored.session.promote.promotions, 2);
        assert_eq!(restored.session.promote.demotions, 1);
        assert_eq!(restored.session.trace.events.len(), 3);
        assert_eq!(restored.session.trace.current, Precision::DD);
        assert_eq!(restored.session.trace.events[0].reason, "loss_of_digits");
        assert_eq!(restored.session.trace.events[1].reason, "ill_conditioned");
        assert_eq!(restored.session.trace.events[2].reason, "stabilized");
        assert_eq!(restored.trusted_result.computed_at, Precision::DD);
        assert!(restored.trusted_result.verified);
        assert!(restored.trusted_result.reliable_digits >= 19);
        assert!((restored.trusted_result.value_f64 - std::f64::consts::PI).abs() < 1e-15);
    }

    #[test]
    fn multiprecision_foundation_pack_rejects_invalid_text() {
        let invalid_pack = "\
pack_id: wrong_pack\n\
schema_version: 1\n\
version_tag: hala.numeric.multiprecision.foundation.v1\n\
asset_bundle: project_package.multiprecision_foundation\n\
encoding: utf-8\n\
unit: dimensionless\n\
label: broken\n\
created_at_ns: 1\n\
declared_precision: DD\n\
project_route: hala://project/numeric/multiprecision\n\
data_route: hala://data/numeric/multiprecision\n\
report_route: hala://report/numeric/multiprecision\n\
session.active_prec: DD\n\
session.operation_count: 1\n\
promote.policy: ALWAYS\n\
promote.max_prec: ARB\n\
promote.loss_threshold: 4.0\n\
promote.condition_threshold: 1.0e8\n\
promote.promotions_done: 1\n\
promote.demotions_done: 0\n\
trace.count: 1\n\
trace.current_prec: DD\n\
trace.0.from: F64\n\
trace.0.to: DD\n\
trace.0.reason: loss_of_digits\n\
trusted.value_f64: 3.1415926535897931e0\n\
trusted.value_dd_hi: 3.1415926535897931e0\n\
trusted.value_dd_lo: 1.2246467991473532e-16\n\
trusted.computed_at: DD\n\
trusted.estimated_error: 1.0e-20\n\
trusted.reliable_digits: 20\n\
trusted.verified: 1\n";
        assert!(MultiprecisionFoundationPack::from_text(invalid_pack).is_err());

        let missing_trace_reason = "\
pack_id: multiprecision_result_object_pack\n\
schema_version: 1\n\
version_tag: hala.numeric.multiprecision.foundation.v1\n\
asset_bundle: project_package.multiprecision_foundation\n\
encoding: utf-8\n\
unit: dimensionless\n\
label: broken\n\
created_at_ns: 1\n\
declared_precision: DD\n\
project_route: hala://project/numeric/multiprecision\n\
data_route: hala://data/numeric/multiprecision\n\
report_route: hala://report/numeric/multiprecision\n\
session.active_prec: DD\n\
session.operation_count: 1\n\
promote.policy: ALWAYS\n\
promote.max_prec: ARB\n\
promote.loss_threshold: 4.0\n\
promote.condition_threshold: 1.0e8\n\
promote.promotions_done: 1\n\
promote.demotions_done: 0\n\
trace.count: 1\n\
trace.current_prec: DD\n\
trace.0.from: F64\n\
trace.0.to: DD\n\
trusted.value_f64: 3.1415926535897931e0\n\
trusted.value_dd_hi: 3.1415926535897931e0\n\
trusted.value_dd_lo: 1.2246467991473532e-16\n\
trusted.computed_at: DD\n\
trusted.estimated_error: 1.0e-20\n\
trusted.reliable_digits: 20\n\
trusted.verified: 1\n";
        assert!(MultiprecisionFoundationPack::from_text(missing_trace_reason).is_err());
    }

    #[test]
    fn float_model_foundation_pack_text_roundtrip() {
        let family = *precision_family_declaration("float80").expect("float80 declaration");
        let mut env = FloatEnvironment::default_f64();
        env.precision = family;
        env.set_rounding_mode(RoundingMode::TowardZero);
        env.exceptions
            .overflow
            .raise_with_context(f64::MAX, "float_model.test.overflow", 99);
        env.exceptions
            .inexact
            .raise_with_context(1.0 / 3.0, "float_model.test.inexact", 123);

        let rounding_snapshot = env.save_rounding_snapshot();
        let exception_archive = env.exception_flag_record_archive();
        let reference_archive = reference_compare_with_policy_f64(
            2.0f64.sqrt(),
            std::f64::consts::SQRT_2,
            1e-12,
            1e-12,
            4,
        )
        .to_archive();

        let pack = FloatModelFoundationPack::foundation_freeze(
            "proxy_precision_exception_replay",
            family,
            rounding_snapshot,
            exception_archive,
            reference_archive,
        )
        .unwrap();
        let text = pack.to_text().unwrap();
        let restored = FloatModelFoundationPack::from_text(&text).unwrap();

        assert_eq!(
            restored.schema_version,
            FloatModelFoundationPack::SCHEMA_VERSION
        );
        assert_eq!(restored.pack_id, FloatModelFoundationPack::PACK_ID);
        assert_eq!(restored.version_tag, FloatModelFoundationPack::VERSION_TAG);
        assert_eq!(
            restored.asset_bundle,
            FloatModelFoundationPack::ASSET_BUNDLE
        );
        assert_eq!(restored.encoding, FloatModelFoundationPack::ENCODING);
        assert_eq!(restored.unit, FloatModelFoundationPack::UNIT);
        assert_eq!(restored.label, "proxy_precision_exception_replay");
        assert!(restored.created_at_ns > 0);
        assert_eq!(
            restored.precision_family_object_id,
            FloatModelFoundationPack::PRECISION_FAMILY_OBJECT_ID
        );
        assert_eq!(
            restored.rounding_mode_object_id,
            FloatModelFoundationPack::ROUNDING_MODE_OBJECT_ID
        );
        assert_eq!(restored.precision_family.name, "float80");
        assert!(restored.precision_family.proxy_declaration);
        assert!(restored.precision_family.max_finite.is_infinite());
        assert_eq!(
            restored.rounding_snapshot.current_mode,
            RoundingMode::TowardZero
        );
        assert_eq!(
            restored.precision_family_project_route,
            FloatModelFoundationPack::PROJECT_PRECISION_FAMILY_ROUTE
        );
        assert_eq!(
            restored.reference_comparison_project_route,
            FloatModelFoundationPack::PROJECT_REFERENCE_COMPARISON_ROUTE
        );
        assert!(restored
            .exception_flag_record
            .active_flags
            .contains(&FpException::Overflow));
        assert!(restored
            .exception_flag_record
            .active_flags
            .contains(&FpException::Inexact));
        assert_eq!(
            restored
                .exception_flag_record
                .overflow
                .first_trigger_location
                .as_deref(),
            Some("float_model.test.overflow")
        );
        assert_eq!(
            restored
                .exception_flag_record
                .inexact
                .first_trigger_location
                .as_deref(),
            Some("float_model.test.inexact")
        );
        assert!(
            restored
                .reference_comparison_archive
                .comparison
                .within_abs_tol
        );
        assert!(
            restored
                .reference_comparison_archive
                .comparison
                .within_rel_tol
        );
        assert!(
            restored
                .reference_comparison_archive
                .comparison
                .within_ulp_tol
        );
        assert!(restored.reference_comparison_archive.comparison.passed);
    }

    #[test]
    fn float_model_foundation_pack_rejects_invalid_text() {
        let family = *precision_family_declaration("float80").expect("float80 declaration");
        let mut env = FloatEnvironment::default_f64();
        env.precision = family;
        env.set_rounding_mode(RoundingMode::TowardZero);
        env.exceptions
            .overflow
            .raise_with_context(f64::MAX, "float_model.test.overflow", 99);

        let text = FloatModelFoundationPack::foundation_freeze(
            "broken_float_model_pack",
            family,
            env.save_rounding_snapshot(),
            env.exception_flag_record_archive(),
            reference_compare_with_policy_f64(
                std::f64::consts::SQRT_2,
                std::f64::consts::SQRT_2,
                0.0,
                0.0,
                4,
            )
            .to_archive(),
        )
        .unwrap()
        .to_text()
        .unwrap();

        let wrong_pack = text.replacen(
            "pack_id: float_model_result_object_pack",
            "pack_id: wrong_pack",
            1,
        );
        assert!(FloatModelFoundationPack::from_text(&wrong_pack).is_err());

        let drifted_precision =
            text.replacen("precision.total_bits: 80", "precision.total_bits: 81", 1);
        assert!(FloatModelFoundationPack::from_text(&drifted_precision).is_err());
    }

    #[test]
    fn float_model_foundation_pack_contract_assets_match_constants() {
        assert!(
            float_model_foundation_contract_json().contains(FloatModelFoundationPack::VERSION_TAG)
        );
        assert!(float_model_result_object_pack_json().contains(FloatModelFoundationPack::PACK_ID));
        assert!(float_model_workspace_entry_json()
            .contains(FloatModelFoundationPack::WORKSPACE_ENTRY_ID));
        assert!(float_model_workspace_entry_json()
            .contains(FloatModelFoundationPack::DESKTOP_REFERENCE_COMPARISON_ROUTE));
        assert!(float_model_workspace_entry_json()
            .contains(FloatModelFoundationPack::SCHEDULER_REFERENCE_COMPARISON_ROUTE));
        assert!(float_model_workspace_entry_json()
            .contains(FloatModelFoundationPack::PROJECT_REFERENCE_COMPARISON_ROUTE));
        assert!(float_model_workspace_entry_json()
            .contains(FloatModelFoundationPack::PROJECT_EXCEPTION_FLAG_ROUTE));
    }

    #[test]
    fn foundation_pack_contract_assets_match_constants() {
        assert!(multiprecision_foundation_contract_json()
            .contains(MultiprecisionFoundationPack::VERSION_TAG));
        assert!(multiprecision_result_object_pack_json()
            .contains(MultiprecisionFoundationPack::PACK_ID));
        assert!(multiprecision_project_engineering_package_json()
            .contains(MultiprecisionFoundationPack::ASSET_BUNDLE));
        assert!(multiprecision_workspace_entry_json()
            .contains(MultiprecisionFoundationPack::PROJECT_ROUTE));
        assert!(multiprecision_workspace_entry_json()
            .contains(MultiprecisionFoundationPack::DATA_ROUTE));
        assert!(multiprecision_workspace_entry_json()
            .contains(MultiprecisionFoundationPack::REPORT_ROUTE));
    }
}
