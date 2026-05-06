//! Type-safe DType enum mapping to hala_dtype_t.

use crate::ffi;

/// Data type for HaLa arrays.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[repr(u32)]
pub enum DType {
    F32 = ffi::HALA_F32,
    F64 = ffi::HALA_F64,
    C64 = ffi::HALA_C64,
    C128 = ffi::HALA_C128,
    I32 = ffi::HALA_I32,
    I64 = ffi::HALA_I64,
    U8 = ffi::HALA_U8,
    Bool = ffi::HALA_BOOL,
}

impl DType {
    /// Size in bytes of a single element.
    pub fn size(self) -> usize {
        match self {
            DType::F32 => 4,
            DType::F64 => 8,
            DType::C64 => 8,
            DType::C128 => 16,
            DType::I32 => 4,
            DType::I64 => 8,
            DType::U8 => 1,
            DType::Bool => 1,
        }
    }

    /// Convert from raw C enum value.
    pub fn from_raw(raw: ffi::hala_dtype_t) -> Option<Self> {
        match raw {
            ffi::HALA_F32 => Some(DType::F32),
            ffi::HALA_F64 => Some(DType::F64),
            ffi::HALA_C64 => Some(DType::C64),
            ffi::HALA_C128 => Some(DType::C128),
            ffi::HALA_I32 => Some(DType::I32),
            ffi::HALA_I64 => Some(DType::I64),
            ffi::HALA_U8 => Some(DType::U8),
            ffi::HALA_BOOL => Some(DType::Bool),
            _ => None,
        }
    }

    /// Convert to raw C enum value.
    pub fn to_raw(self) -> ffi::hala_dtype_t {
        self as ffi::hala_dtype_t
    }
}

impl std::fmt::Display for DType {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            DType::F32 => write!(f, "float32"),
            DType::F64 => write!(f, "float64"),
            DType::C64 => write!(f, "complex64"),
            DType::C128 => write!(f, "complex128"),
            DType::I32 => write!(f, "int32"),
            DType::I64 => write!(f, "int64"),
            DType::U8 => write!(f, "uint8"),
            DType::Bool => write!(f, "bool"),
        }
    }
}
