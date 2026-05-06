use std::collections::BTreeMap;

use crate::error::{ErrorCode, RuntimeError, RuntimeResult};

fn invalid_feature(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message)
        .with_context("component", "feature")
}

fn validate_feature_key(key: &str) -> RuntimeResult<()> {
    if key.trim().is_empty() {
        return Err(invalid_feature("feature key must not be empty"));
    }
    if key.chars().any(char::is_whitespace) {
        return Err(invalid_feature("feature key must not contain whitespace")
            .with_context("key", key.to_string()));
    }
    Ok(())
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum FeatureStage {
    Experimental,
    Preview,
    Stable,
    Deprecated,
}

impl FeatureStage {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::Experimental => "experimental",
            Self::Preview => "preview",
            Self::Stable => "stable",
            Self::Deprecated => "deprecated",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum FeatureDecisionSource {
    Default,
    Override,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct FeatureDecision {
    enabled: bool,
    stage: FeatureStage,
    source: FeatureDecisionSource,
    reason: Option<String>,
}

impl FeatureDecision {
    pub const fn is_enabled(&self) -> bool {
        self.enabled
    }

    pub const fn stage(&self) -> FeatureStage {
        self.stage
    }

    pub const fn source(&self) -> FeatureDecisionSource {
        self.source
    }

    pub fn reason(&self) -> Option<&str> {
        self.reason.as_deref()
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct FeatureGate {
    key: String,
    stage: FeatureStage,
    owner: String,
    summary: String,
    default_enabled: bool,
    requires_explicit_opt_in: bool,
}

impl FeatureGate {
    pub fn new(
        key: impl Into<String>,
        stage: FeatureStage,
        owner: impl Into<String>,
        summary: impl Into<String>,
    ) -> RuntimeResult<Self> {
        let key = key.into();
        validate_feature_key(&key)?;
        let owner = owner.into();
        if owner.trim().is_empty() {
            return Err(invalid_feature("feature owner must not be empty")
                .with_context("key", key));
        }
        let summary = summary.into();
        if summary.trim().is_empty() {
            return Err(invalid_feature("feature summary must not be empty")
                .with_context("key", key));
        }

        let (default_enabled, requires_explicit_opt_in) = match stage {
            FeatureStage::Experimental => (false, true),
            FeatureStage::Preview => (false, false),
            FeatureStage::Stable => (true, false),
            FeatureStage::Deprecated => (true, false),
        };

        Ok(Self {
            key,
            stage,
            owner,
            summary,
            default_enabled,
            requires_explicit_opt_in,
        })
    }

    pub fn key(&self) -> &str {
        &self.key
    }

    pub const fn stage(&self) -> FeatureStage {
        self.stage
    }

    pub fn owner(&self) -> &str {
        &self.owner
    }

    pub fn summary(&self) -> &str {
        &self.summary
    }

    pub const fn default_enabled(&self) -> bool {
        self.default_enabled
    }

    pub const fn requires_explicit_opt_in(&self) -> bool {
        self.requires_explicit_opt_in
    }

    pub fn with_default_enabled(mut self, default_enabled: bool) -> Self {
        self.default_enabled = default_enabled;
        self
    }

    pub fn requiring_explicit_opt_in(mut self) -> Self {
        self.requires_explicit_opt_in = true;
        self
    }
}

#[derive(Debug, Clone, Default)]
pub struct FeatureRegistry {
    gates: BTreeMap<String, FeatureGate>,
    overrides: BTreeMap<String, bool>,
}

impl FeatureRegistry {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn register(&mut self, gate: FeatureGate) -> RuntimeResult<()> {
        if self.gates.contains_key(gate.key()) {
            return Err(invalid_feature("feature gate already registered")
                .with_context("key", gate.key().to_string()));
        }
        self.gates.insert(gate.key().to_string(), gate);
        Ok(())
    }

    pub fn gate(&self, key: &str) -> Option<&FeatureGate> {
        self.gates.get(key)
    }

    pub fn set_override(&mut self, key: &str, enabled: bool) -> RuntimeResult<()> {
        if !self.gates.contains_key(key) {
            return Err(invalid_feature("cannot override an unknown feature gate")
                .with_context("key", key.to_string()));
        }
        self.overrides.insert(key.to_string(), enabled);
        Ok(())
    }

    pub fn clear_override(&mut self, key: &str) {
        self.overrides.remove(key);
    }

    pub fn evaluate(&self, key: &str) -> RuntimeResult<FeatureDecision> {
        let gate = self.gates.get(key).ok_or_else(|| {
            invalid_feature("feature gate is not registered").with_context("key", key.to_string())
        })?;

        if let Some(enabled) = self.overrides.get(key) {
            return Ok(FeatureDecision {
                enabled: *enabled,
                stage: gate.stage(),
                source: FeatureDecisionSource::Override,
                reason: Some("explicit override".to_string()),
            });
        }

        let (enabled, reason) = if gate.requires_explicit_opt_in() && !gate.default_enabled() {
            (false, Some("explicit opt-in required".to_string()))
        } else if gate.stage() == FeatureStage::Deprecated {
            (gate.default_enabled(), Some("feature is deprecated".to_string()))
        } else {
            (gate.default_enabled(), None)
        };

        Ok(FeatureDecision {
            enabled,
            stage: gate.stage(),
            source: FeatureDecisionSource::Default,
            reason,
        })
    }

    pub fn is_enabled(&self, key: &str) -> RuntimeResult<bool> {
        Ok(self.evaluate(key)?.is_enabled())
    }
}
