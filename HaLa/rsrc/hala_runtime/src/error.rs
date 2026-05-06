use std::any::Any;
use std::collections::BTreeMap;
use std::error::Error as StdError;
use std::fmt;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum ErrorCategory {
    InvalidInput,
    Resource,
    Execution,
    Internal,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[repr(u16)]
pub enum ErrorCode {
    InvalidArgument = 1000,
    InvalidState = 1001,
    UnsupportedOperation = 1002,
    OutOfMemory = 2000,
    UnsupportedAlignment = 2001,
    Cancelled = 3000,
    RuntimeFault = 3001,
    Internal = 9000,
}

impl ErrorCode {
    pub const fn as_u16(self) -> u16 {
        self as u16
    }

    pub const fn category(self) -> ErrorCategory {
        match self {
            Self::InvalidArgument | Self::InvalidState | Self::UnsupportedOperation => {
                ErrorCategory::InvalidInput
            }
            Self::OutOfMemory | Self::UnsupportedAlignment => ErrorCategory::Resource,
            Self::Cancelled | Self::RuntimeFault => ErrorCategory::Execution,
            Self::Internal => ErrorCategory::Internal,
        }
    }
}

#[derive(Debug)]
pub struct RuntimeError {
    code: ErrorCode,
    message: String,
    context: BTreeMap<String, String>,
    cause: Option<Box<dyn StdError + Send + Sync + 'static>>,
}

impl RuntimeError {
    pub fn new(code: ErrorCode, message: impl Into<String>) -> Self {
        Self {
            code,
            message: message.into(),
            context: BTreeMap::new(),
            cause: None,
        }
    }

    pub fn with_context(mut self, key: impl Into<String>, value: impl Into<String>) -> Self {
        self.context.insert(key.into(), value.into());
        self
    }

    pub fn with_cause<E>(mut self, cause: E) -> Self
    where
        E: StdError + Send + Sync + 'static,
    {
        self.cause = Some(Box::new(cause));
        self
    }

    pub fn code(&self) -> ErrorCode {
        self.code
    }

    pub fn category(&self) -> ErrorCategory {
        self.code.category()
    }

    pub fn message(&self) -> &str {
        &self.message
    }

    pub fn context(&self) -> &BTreeMap<String, String> {
        &self.context
    }
}

impl fmt::Display for RuntimeError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{} ({:?}): {}", self.code.as_u16(), self.code, self.message)?;
        if !self.context.is_empty() {
            write!(f, " [")?;
            for (index, (key, value)) in self.context.iter().enumerate() {
                if index > 0 {
                    write!(f, ", ")?;
                }
                write!(f, "{}={}", key, value)?;
            }
            write!(f, "]")?;
        }
        Ok(())
    }
}

impl StdError for RuntimeError {
    fn source(&self) -> Option<&(dyn StdError + 'static)> {
        self.cause.as_deref().map(|cause| cause as &(dyn StdError + 'static))
    }
}

impl From<std::alloc::LayoutError> for RuntimeError {
    fn from(_: std::alloc::LayoutError) -> Self {
        Self::new(ErrorCode::InvalidArgument, "invalid allocation layout")
    }
}

pub type RuntimeResult<T> = Result<T, RuntimeError>;

pub fn normalize_panic(payload: Box<dyn Any + Send + 'static>) -> RuntimeError {
    let message = if let Some(msg) = payload.downcast_ref::<&'static str>() {
        (*msg).to_string()
    } else if let Some(msg) = payload.downcast_ref::<String>() {
        msg.clone()
    } else {
        "non-string panic payload".to_string()
    };

    RuntimeError::new(
        ErrorCode::RuntimeFault,
        format!("panic normalized at execution boundary: {message}"),
    )
    .with_context("boundary", "execution")
}
