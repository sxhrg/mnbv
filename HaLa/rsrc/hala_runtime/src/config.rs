use std::collections::BTreeMap;

use crate::error::{ErrorCode, RuntimeError, RuntimeResult};

fn invalid_config(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message)
        .with_context("component", "config")
}

fn validate_key(key: &str) -> RuntimeResult<()> {
    if key.trim().is_empty() {
        return Err(invalid_config("config key must not be empty"));
    }
    if key.split('.').any(|segment| segment.trim().is_empty()) {
        return Err(invalid_config("config key must not contain empty path segments")
            .with_context("key", key.to_string()));
    }
    Ok(())
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum ConfigLayerKind {
    Default = 0,
    System = 1,
    Project = 2,
    Session = 3,
    Override = 4,
}

impl ConfigLayerKind {
    pub const fn precedence(self) -> u8 {
        self as u8
    }
}

#[derive(Debug, Clone, PartialEq)]
pub enum ConfigValue {
    Bool(bool),
    Integer(i64),
    Float(f64),
    Text(String),
}

impl ConfigValue {
    pub const fn as_bool(&self) -> Option<bool> {
        match self {
            Self::Bool(value) => Some(*value),
            _ => None,
        }
    }

    pub const fn as_integer(&self) -> Option<i64> {
        match self {
            Self::Integer(value) => Some(*value),
            _ => None,
        }
    }

    pub const fn as_float(&self) -> Option<f64> {
        match self {
            Self::Float(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_text(&self) -> Option<&str> {
        match self {
            Self::Text(value) => Some(value.as_str()),
            _ => None,
        }
    }
}

impl From<bool> for ConfigValue {
    fn from(value: bool) -> Self {
        Self::Bool(value)
    }
}

impl From<i64> for ConfigValue {
    fn from(value: i64) -> Self {
        Self::Integer(value)
    }
}

impl From<f64> for ConfigValue {
    fn from(value: f64) -> Self {
        Self::Float(value)
    }
}

impl From<String> for ConfigValue {
    fn from(value: String) -> Self {
        Self::Text(value)
    }
}

impl From<&str> for ConfigValue {
    fn from(value: &str) -> Self {
        Self::Text(value.to_string())
    }
}

#[derive(Debug, Clone)]
pub struct ConfigLayer {
    name: String,
    kind: ConfigLayerKind,
    values: BTreeMap<String, ConfigValue>,
}

impl ConfigLayer {
    pub fn new(name: impl Into<String>, kind: ConfigLayerKind) -> RuntimeResult<Self> {
        let name = name.into();
        if name.trim().is_empty() {
            return Err(invalid_config("config layer name must not be empty"));
        }
        Ok(Self {
            name,
            kind,
            values: BTreeMap::new(),
        })
    }

    pub fn name(&self) -> &str {
        &self.name
    }

    pub const fn kind(&self) -> ConfigLayerKind {
        self.kind
    }

    pub fn insert(&mut self, key: impl Into<String>, value: impl Into<ConfigValue>) -> RuntimeResult<()> {
        let key = key.into();
        validate_key(&key)?;
        self.values.insert(key, value.into());
        Ok(())
    }

    pub fn remove(&mut self, key: &str) -> RuntimeResult<Option<ConfigValue>> {
        validate_key(key)?;
        Ok(self.values.remove(key))
    }

    pub fn get(&self, key: &str) -> RuntimeResult<Option<&ConfigValue>> {
        validate_key(key)?;
        Ok(self.values.get(key))
    }
}

#[derive(Debug, Clone, Default)]
pub struct LayeredConfig {
    layers: Vec<ConfigLayer>,
}

impl LayeredConfig {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn push_layer(&mut self, layer: ConfigLayer) -> RuntimeResult<()> {
        if self.layers.iter().any(|existing| existing.name() == layer.name()) {
            return Err(invalid_config("duplicate config layer name")
                .with_context("layer", layer.name().to_string()));
        }
        self.layers.push(layer);
        Ok(())
    }

    pub fn layers(&self) -> &[ConfigLayer] {
        &self.layers
    }

    pub fn resolve(&self, key: &str) -> RuntimeResult<Option<&ConfigValue>> {
        validate_key(key)?;
        let mut selected: Option<(u8, usize, &ConfigValue)> = None;
        for (ordinal, layer) in self.layers.iter().enumerate() {
            if let Some(value) = layer.values.get(key) {
                let precedence = layer.kind().precedence();
                match selected {
                    Some((best_precedence, best_ordinal, _))
                        if precedence < best_precedence
                            || (precedence == best_precedence && ordinal <= best_ordinal) => {}
                    _ => {
                        selected = Some((precedence, ordinal, value));
                    }
                }
            }
        }
        Ok(selected.map(|(_, _, value)| value))
    }

    pub fn get_bool(&self, key: &str) -> RuntimeResult<Option<bool>> {
        Ok(self.resolve(key)?.and_then(ConfigValue::as_bool))
    }

    pub fn get_integer(&self, key: &str) -> RuntimeResult<Option<i64>> {
        Ok(self.resolve(key)?.and_then(ConfigValue::as_integer))
    }

    pub fn get_float(&self, key: &str) -> RuntimeResult<Option<f64>> {
        Ok(self.resolve(key)?.and_then(ConfigValue::as_float))
    }

    pub fn get_text(&self, key: &str) -> RuntimeResult<Option<&str>> {
        Ok(self.resolve(key)?.and_then(ConfigValue::as_text))
    }

    pub fn merged_view(&self) -> BTreeMap<String, ConfigValue> {
        let mut entries: Vec<(u8, usize, &String, &ConfigValue)> = Vec::new();
        for (ordinal, layer) in self.layers.iter().enumerate() {
            for (key, value) in &layer.values {
                entries.push((layer.kind().precedence(), ordinal, key, value));
            }
        }
        entries.sort_by_key(|entry| (entry.0, entry.1));

        let mut merged = BTreeMap::new();
        for (_, _, key, value) in entries {
            merged.insert(key.clone(), value.clone());
        }
        merged
    }
}
