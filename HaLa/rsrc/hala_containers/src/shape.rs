use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

pub trait ShapeCodec {
    type Encoded;

    fn encode_shape(shape: &Shape) -> Self::Encoded;
    fn decode_shape(encoded: &Self::Encoded) -> RuntimeResult<Shape>;
}

#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub struct Shape {
    extents: Vec<usize>,
    element_count: usize,
}

impl Shape {
    pub fn scalar() -> Self {
        Self {
            extents: Vec::new(),
            element_count: 1,
        }
    }

    pub fn new(extents: impl Into<Vec<usize>>) -> RuntimeResult<Self> {
        let extents = extents.into();
        let element_count = extents.iter().enumerate().try_fold(1usize, |acc, (axis, &extent)| {
            if extent == 0 {
                return Err(RuntimeError::new(ErrorCode::InvalidArgument, "shape extent must be non-zero")
                    .with_context("axis", axis.to_string()));
            }

            acc.checked_mul(extent).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "shape element count overflow")
                    .with_context("axis", axis.to_string())
                    .with_context("extent", extent.to_string())
            })
        })?;

        Ok(Self { extents, element_count })
    }

    pub fn from_slice(extents: &[usize]) -> RuntimeResult<Self> {
        Self::new(extents.to_vec())
    }

    pub fn rank(&self) -> usize {
        self.extents.len()
    }

    pub fn is_scalar(&self) -> bool {
        self.extents.is_empty()
    }

    pub fn extents(&self) -> &[usize] {
        &self.extents
    }

    pub fn extent(&self, axis: usize) -> Option<usize> {
        self.extents.get(axis).copied()
    }

    pub fn element_count(&self) -> usize {
        self.element_count
    }

    pub fn validate_index(&self, index: &[usize]) -> RuntimeResult<()> {
        if index.len() != self.rank() {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "index rank mismatch")
                .with_context("index_rank", index.len().to_string())
                .with_context("shape_rank", self.rank().to_string()));
        }

        for (axis, (&value, &extent)) in index.iter().zip(self.extents.iter()).enumerate() {
            if value >= extent {
                return Err(RuntimeError::new(ErrorCode::InvalidArgument, "index out of bounds")
                    .with_context("axis", axis.to_string())
                    .with_context("index", value.to_string())
                    .with_context("extent", extent.to_string()));
            }
        }

        Ok(())
    }
}
