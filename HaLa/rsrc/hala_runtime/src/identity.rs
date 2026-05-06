use std::fmt;
use std::str::FromStr;
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::{SystemTime, UNIX_EPOCH};

use crate::error::{ErrorCode, RuntimeError, RuntimeResult};

static OBJECT_COUNTER: AtomicU64 = AtomicU64::new(1);

fn invalid_identity(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message)
        .with_context("component", "identity")
}

#[repr(u8)]
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub enum ObjectNamespace {
    Core = 1,
    Project = 2,
    Asset = 3,
    Task = 4,
    Result = 5,
    Plugin = 6,
    User = 7,
}

impl ObjectNamespace {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::Core => "core",
            Self::Project => "project",
            Self::Asset => "asset",
            Self::Task => "task",
            Self::Result => "result",
            Self::Plugin => "plugin",
            Self::User => "user",
        }
    }
}

impl fmt::Display for ObjectNamespace {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(self.as_str())
    }
}

impl FromStr for ObjectNamespace {
    type Err = RuntimeError;

    fn from_str(value: &str) -> Result<Self, Self::Err> {
        match value {
            "core" => Ok(Self::Core),
            "project" => Ok(Self::Project),
            "asset" => Ok(Self::Asset),
            "task" => Ok(Self::Task),
            "result" => Ok(Self::Result),
            "plugin" => Ok(Self::Plugin),
            "user" => Ok(Self::User),
            _ => Err(invalid_identity("unknown object namespace")
                .with_context("namespace", value.to_string())),
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct ObjectId(u128);

impl ObjectId {
    pub fn new(namespace: ObjectNamespace) -> Self {
        let now = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap_or_default();
        let seconds = (now.as_secs() & 0x0000_FFFF_FFFF_FFFF) as u128;
        let nanos = now.subsec_nanos() as u128;
        let pid = (std::process::id() & 0xFFFF) as u128;
        let counter = (OBJECT_COUNTER.fetch_add(1, Ordering::Relaxed) & 0x00FF_FFFF) as u128;
        let value = ((namespace as u128) << 120) | (seconds << 72) | (nanos << 40) | (pid << 24) | counter;
        Self(value)
    }

    pub const fn from_u128(value: u128) -> Self {
        Self(value)
    }

    pub const fn as_u128(self) -> u128 {
        self.0
    }

    pub fn namespace(self) -> ObjectNamespace {
        match ((self.0 >> 120) & 0xFF) as u8 {
            1 => ObjectNamespace::Core,
            2 => ObjectNamespace::Project,
            3 => ObjectNamespace::Asset,
            4 => ObjectNamespace::Task,
            5 => ObjectNamespace::Result,
            6 => ObjectNamespace::Plugin,
            _ => ObjectNamespace::User,
        }
    }

    pub fn to_hex(self) -> String {
        format!("{:032x}", self.0)
    }

    pub fn parse(value: &str) -> RuntimeResult<Self> {
        let trimmed = value.trim();
        let hex = trimmed.strip_prefix("0x").unwrap_or(trimmed);
        if hex.len() != 32 || !hex.chars().all(|ch| ch.is_ascii_hexdigit()) {
            return Err(invalid_identity("object id must be a 128-bit hexadecimal value")
                .with_context("value", trimmed.to_string()));
        }
        let parsed = u128::from_str_radix(hex, 16).map_err(|_| {
            invalid_identity("failed to parse object id").with_context("value", trimmed.to_string())
        })?;
        Ok(Self(parsed))
    }

    pub fn stable_ref(self) -> StableRef {
        StableRef::new(self)
    }
}

impl fmt::Display for ObjectId {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{:032x}", self.0)
    }
}

impl FromStr for ObjectId {
    type Err = RuntimeError;

    fn from_str(value: &str) -> Result<Self, Self::Err> {
        Self::parse(value)
    }
}

#[derive(Debug, Clone, PartialEq, Eq, Hash)]
pub struct StableRef {
    namespace: ObjectNamespace,
    id: ObjectId,
    generation: u32,
    fragment: Option<String>,
}

impl StableRef {
    pub fn new(id: ObjectId) -> Self {
        Self {
            namespace: id.namespace(),
            id,
            generation: 0,
            fragment: None,
        }
    }

    pub const fn namespace(&self) -> ObjectNamespace {
        self.namespace
    }

    pub const fn id(&self) -> ObjectId {
        self.id
    }

    pub const fn generation(&self) -> u32 {
        self.generation
    }

    pub fn fragment(&self) -> Option<&str> {
        self.fragment.as_deref()
    }

    pub fn with_generation(mut self, generation: u32) -> Self {
        self.generation = generation;
        self
    }

    pub fn with_fragment(mut self, fragment: impl Into<String>) -> RuntimeResult<Self> {
        let fragment = fragment.into();
        if fragment.trim().is_empty() {
            return Err(invalid_identity("stable ref fragment must not be empty"));
        }
        self.fragment = Some(fragment);
        Ok(self)
    }

    pub fn to_uri(&self) -> String {
        let mut text = format!("hala:{}:{}@{}", self.namespace, self.id, self.generation);
        if let Some(fragment) = &self.fragment {
            text.push('#');
            text.push_str(fragment);
        }
        text
    }

    pub fn parse(value: &str) -> RuntimeResult<Self> {
        let (main, fragment) = match value.split_once('#') {
            Some((prefix, suffix)) => (prefix, Some(suffix.to_string())),
            None => (value, None),
        };
        let (identity, generation) = main.rsplit_once('@').ok_or_else(|| {
            invalid_identity("stable ref must include a generation suffix")
                .with_context("value", value.to_string())
        })?;

        let generation = generation.parse::<u32>().map_err(|_| {
            invalid_identity("stable ref generation must be an unsigned integer")
                .with_context("generation", generation.to_string())
        })?;

        let mut parts = identity.split(':');
        let scheme = parts.next();
        let namespace = parts.next();
        let object_id = parts.next();
        if scheme != Some("hala") || namespace.is_none() || object_id.is_none() || parts.next().is_some() {
            return Err(invalid_identity("stable ref must use hala:<namespace>:<object-id>@<generation>")
                .with_context("value", value.to_string()));
        }

        let namespace = namespace.unwrap().parse::<ObjectNamespace>()?;
        let object_id = object_id.unwrap().parse::<ObjectId>()?;
        let mut stable_ref = Self::new(object_id).with_generation(generation);
        if stable_ref.namespace != namespace {
            return Err(invalid_identity("stable ref namespace does not match object id")
                .with_context("expected", stable_ref.namespace.to_string())
                .with_context("observed", namespace.to_string()));
        }
        if let Some(fragment) = fragment {
            stable_ref = stable_ref.with_fragment(fragment)?;
        }
        Ok(stable_ref)
    }
}

impl fmt::Display for StableRef {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.to_uri())
    }
}

impl FromStr for StableRef {
    type Err = RuntimeError;

    fn from_str(value: &str) -> Result<Self, Self::Err> {
        Self::parse(value)
    }
}
