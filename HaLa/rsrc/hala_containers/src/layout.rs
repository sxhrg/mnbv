use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

use crate::shape::Shape;

pub trait LayoutCodec {
    type Encoded;

    fn encode_layout(layout: &StridedLayout) -> Self::Encoded;
    fn decode_layout(encoded: &Self::Encoded) -> RuntimeResult<StridedLayout>;
}

#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub struct StridedLayout {
    shape: Shape,
    strides: Vec<usize>,
    offset: usize,
}

pub fn row_major_strides(extents: &[usize]) -> RuntimeResult<Vec<usize>> {
    let mut strides = vec![0usize; extents.len()];
    let mut running = 1usize;

    for axis in (0..extents.len()).rev() {
        let extent = extents[axis];
        if extent == 0 {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "layout extent must be non-zero")
                .with_context("axis", axis.to_string()));
        }
        strides[axis] = running;
        running = running.checked_mul(extent).ok_or_else(|| {
            RuntimeError::new(ErrorCode::InvalidArgument, "row-major stride derivation overflow")
                .with_context("axis", axis.to_string())
                .with_context("extent", extent.to_string())
        })?;
    }

    Ok(strides)
}

impl StridedLayout {
    pub fn row_major(shape: Shape) -> RuntimeResult<Self> {
        let strides = row_major_strides(shape.extents())?;
        Self::new(shape, strides, 0)
    }

    pub fn new(shape: Shape, strides: Vec<usize>, offset: usize) -> RuntimeResult<Self> {
        if strides.len() != shape.rank() {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "layout rank mismatch")
                .with_context("shape_rank", shape.rank().to_string())
                .with_context("stride_rank", strides.len().to_string()));
        }

        if shape.is_scalar() {
            return Ok(Self { shape, strides, offset });
        }

        let mut max_index = offset;
        for (axis, (&extent, &stride)) in shape.extents().iter().zip(strides.iter()).enumerate() {
            if stride == 0 {
                return Err(RuntimeError::new(ErrorCode::InvalidArgument, "stride must be non-zero")
                    .with_context("axis", axis.to_string()));
            }

            let axis_span = (extent - 1).checked_mul(stride).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "layout span overflow")
                    .with_context("axis", axis.to_string())
                    .with_context("extent", extent.to_string())
                    .with_context("stride", stride.to_string())
            })?;
            max_index = max_index.checked_add(axis_span).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "layout reachable offset overflow")
                    .with_context("axis", axis.to_string())
            })?;
        }

        let _ = max_index;
        Ok(Self { shape, strides, offset })
    }

    pub fn shape(&self) -> &Shape {
        &self.shape
    }

    pub fn strides(&self) -> &[usize] {
        &self.strides
    }

    pub fn offset(&self) -> usize {
        self.offset
    }

    pub fn is_contiguous_row_major(&self) -> bool {
        match row_major_strides(self.shape.extents()) {
            Ok(expected) => self.offset == 0 && self.strides == expected,
            Err(_) => false,
        }
    }

    pub fn required_len(&self) -> RuntimeResult<usize> {
        if self.shape.is_scalar() {
            return self.offset.checked_add(1).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "layout storage length overflow")
            });
        }

        let mut last = self.offset;
        for (&extent, &stride) in self.shape.extents().iter().zip(self.strides.iter()) {
            last = last.checked_add((extent - 1).checked_mul(stride).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "layout storage length overflow")
            })?).ok_or_else(|| RuntimeError::new(ErrorCode::InvalidArgument, "layout storage length overflow"))?;
        }
        last.checked_add(1).ok_or_else(|| RuntimeError::new(ErrorCode::InvalidArgument, "layout storage length overflow"))
    }

    pub fn linear_index(&self, index: &[usize]) -> RuntimeResult<usize> {
        self.shape.validate_index(index)?;
        index.iter().zip(self.strides.iter()).try_fold(self.offset, |acc, (&i, &stride)| {
            acc.checked_add(i.checked_mul(stride).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "linear index overflow")
            })?).ok_or_else(|| RuntimeError::new(ErrorCode::InvalidArgument, "linear index overflow"))
        })
    }

    pub fn sublayout(&self, start: &[usize], extents: &[usize]) -> RuntimeResult<Self> {
        if start.len() != self.shape.rank() || extents.len() != self.shape.rank() {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "sublayout rank mismatch")
                .with_context("shape_rank", self.shape.rank().to_string())
                .with_context("start_rank", start.len().to_string())
                .with_context("extent_rank", extents.len().to_string()));
        }

        let mut new_extents = Vec::with_capacity(extents.len());
        let mut new_offset = self.offset;
        for axis in 0..self.shape.rank() {
            let parent_extent = self.shape.extent(axis).unwrap();
            let axis_start = start[axis];
            let axis_extent = extents[axis];
            if axis_extent == 0 {
                return Err(RuntimeError::new(ErrorCode::InvalidArgument, "subview extent must be non-zero")
                    .with_context("axis", axis.to_string()));
            }
            let end = axis_start.checked_add(axis_extent).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "subview range overflow")
                    .with_context("axis", axis.to_string())
            })?;
            if axis_start >= parent_extent || end > parent_extent {
                return Err(RuntimeError::new(ErrorCode::InvalidArgument, "subview range out of bounds")
                    .with_context("axis", axis.to_string())
                    .with_context("start", axis_start.to_string())
                    .with_context("extent", axis_extent.to_string())
                    .with_context("parent_extent", parent_extent.to_string()));
            }
            new_offset = new_offset.checked_add(axis_start.checked_mul(self.strides[axis]).ok_or_else(|| {
                RuntimeError::new(ErrorCode::InvalidArgument, "subview offset overflow")
                    .with_context("axis", axis.to_string())
            })?).ok_or_else(|| RuntimeError::new(ErrorCode::InvalidArgument, "subview offset overflow"))?;
            new_extents.push(axis_extent);
        }

        Self::new(Shape::new(new_extents)?, self.strides.clone(), new_offset)
    }
}
