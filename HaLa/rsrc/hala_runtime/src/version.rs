use std::fmt;
use std::str::FromStr;

use crate::error::{ErrorCode, RuntimeError, RuntimeResult};

fn invalid_version(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message)
        .with_context("component", "version")
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct SemanticVersion {
    major: u16,
    minor: u16,
    patch: u16,
}

impl SemanticVersion {
    pub const fn new(major: u16, minor: u16, patch: u16) -> Self {
        Self { major, minor, patch }
    }

    pub const fn major(self) -> u16 {
        self.major
    }

    pub const fn minor(self) -> u16 {
        self.minor
    }

    pub const fn patch(self) -> u16 {
        self.patch
    }
}

impl fmt::Display for SemanticVersion {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}.{}.{}", self.major, self.minor, self.patch)
    }
}

impl FromStr for SemanticVersion {
    type Err = RuntimeError;

    fn from_str(value: &str) -> Result<Self, Self::Err> {
        let mut parts = value.split('.');
        let major = parts
            .next()
            .ok_or_else(|| invalid_version("semantic version must have three numeric segments"))?;
        let minor = parts
            .next()
            .ok_or_else(|| invalid_version("semantic version must have three numeric segments"))?;
        let patch = parts
            .next()
            .ok_or_else(|| invalid_version("semantic version must have three numeric segments"))?;
        if parts.next().is_some() {
            return Err(invalid_version("semantic version must have exactly three segments")
                .with_context("value", value.to_string()));
        }

        let parse_segment = |segment: &str, name: &str| -> RuntimeResult<u16> {
            segment.parse::<u16>().map_err(|_| {
                invalid_version("semantic version segments must be unsigned integers")
                    .with_context("segment", name.to_string())
                    .with_context("value", segment.to_string())
            })
        };

        Ok(Self::new(
            parse_segment(major, "major")?,
            parse_segment(minor, "minor")?,
            parse_segment(patch, "patch")?,
        ))
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum CompatibilityLevel {
    Exact,
    BackwardCompatible,
    ForwardCompatible,
    Breaking,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub struct CompatibilityWindow {
    current: SemanticVersion,
    minimum_reader: SemanticVersion,
    minimum_writer: SemanticVersion,
}

impl CompatibilityWindow {
    pub fn new(
        current: SemanticVersion,
        minimum_reader: SemanticVersion,
        minimum_writer: SemanticVersion,
    ) -> RuntimeResult<Self> {
        if minimum_reader.major() != current.major() || minimum_writer.major() != current.major() {
            return Err(invalid_version("compatibility window must stay within a single major version")
                .with_context("current", current.to_string())
                .with_context("minimum_reader", minimum_reader.to_string())
                .with_context("minimum_writer", minimum_writer.to_string()));
        }
        if minimum_reader > current || minimum_writer > current {
            return Err(invalid_version("minimum reader/writer versions must not exceed current")
                .with_context("current", current.to_string())
                .with_context("minimum_reader", minimum_reader.to_string())
                .with_context("minimum_writer", minimum_writer.to_string()));
        }
        Ok(Self {
            current,
            minimum_reader,
            minimum_writer,
        })
    }

    pub const fn current(self) -> SemanticVersion {
        self.current
    }

    pub const fn minimum_reader(self) -> SemanticVersion {
        self.minimum_reader
    }

    pub const fn minimum_writer(self) -> SemanticVersion {
        self.minimum_writer
    }

    pub fn classify_peer(self, peer: SemanticVersion) -> CompatibilityLevel {
        if peer == self.current {
            CompatibilityLevel::Exact
        } else if peer.major() != self.current.major() {
            CompatibilityLevel::Breaking
        } else if peer > self.current {
            CompatibilityLevel::ForwardCompatible
        } else {
            CompatibilityLevel::BackwardCompatible
        }
    }

    pub fn allows_reader(self, reader: SemanticVersion) -> bool {
        reader.major() == self.current.major() && reader >= self.minimum_reader
    }

    pub fn allows_writer(self, writer: SemanticVersion) -> bool {
        writer.major() == self.current.major()
            && writer >= self.minimum_writer
            && writer <= self.current
    }
}

#[derive(Debug, Clone, PartialEq, Eq, Hash)]
pub struct MigrationTag {
    name: String,
    from: SemanticVersion,
    to: SemanticVersion,
    breaking: bool,
}

impl MigrationTag {
    pub fn new(
        name: impl Into<String>,
        from: SemanticVersion,
        to: SemanticVersion,
        breaking: bool,
    ) -> RuntimeResult<Self> {
        let name = name.into();
        if name.trim().is_empty() {
            return Err(invalid_version("migration tag name must not be empty"));
        }
        if from == to {
            return Err(invalid_version("migration tag must span at least one version")
                .with_context("version", from.to_string()));
        }
        Ok(Self {
            name,
            from,
            to,
            breaking,
        })
    }

    pub fn name(&self) -> &str {
        &self.name
    }

    pub const fn from(&self) -> SemanticVersion {
        self.from
    }

    pub const fn to(&self) -> SemanticVersion {
        self.to
    }

    pub const fn is_breaking(&self) -> bool {
        self.breaking
    }
}
