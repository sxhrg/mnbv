use std::marker::PhantomData;

use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

use crate::{layout::StridedLayout, shape::Shape};

pub trait ViewCodec<T> {
    type Encoded;

    /// Phase 1 intentionally freezes only the metadata-encoding seam.
    /// Reconstructing a view requires downstream storage ownership and
    /// borrow context, so generic decode stays outside `hala_containers`.
    fn encode(layout: &StridedLayout, elements: &[T]) -> Self::Encoded;
}

#[derive(Clone, Debug)]
pub struct ArrayView<'a, T> {
    data: &'a [T],
    layout: StridedLayout,
}

#[derive(Debug)]
pub struct ArrayViewMut<'a, T> {
    data: *mut T,
    len: usize,
    layout: StridedLayout,
    marker: PhantomData<&'a mut T>,
}

impl<'a, T> ArrayView<'a, T> {
    pub fn from_slice_row_major(data: &'a [T], shape: Shape) -> RuntimeResult<Self> {
        Self::row_major(data, shape)
    }

    pub fn new(data: &'a [T], layout: StridedLayout) -> RuntimeResult<Self> {
        let required = layout.required_len()?;
        if data.len() < required {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "buffer shorter than layout reach")
                    .with_context("buffer_len", data.len().to_string())
                    .with_context("required_len", required.to_string()),
            );
        }
        Ok(Self { data, layout })
    }

    pub fn row_major(data: &'a [T], shape: Shape) -> RuntimeResult<Self> {
        Self::new(data, StridedLayout::row_major(shape)?)
    }

    pub fn shape(&self) -> &Shape {
        self.layout.shape()
    }

    pub fn layout(&self) -> &StridedLayout {
        &self.layout
    }

    pub fn get(&self, index: &[usize]) -> RuntimeResult<&'a T> {
        let linear = self.layout.linear_index(index)?;
        self.data
            .get(linear)
            .ok_or_else(|| RuntimeError::new(ErrorCode::InvalidArgument, "index resolved outside buffer"))
    }

    pub fn subview(&self, start: &[usize], extents: &[usize]) -> RuntimeResult<Self> {
        let sublayout = self.layout.sublayout(start, extents)?;
        let required = sublayout.required_len()?;
        if self.data.len() < required {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "subview exceeds buffer"));
        }
        Ok(Self {
            data: self.data,
            layout: sublayout,
        })
    }
}

impl<'a, T> ArrayViewMut<'a, T> {
    pub fn from_mut_slice_row_major(data: &'a mut [T], shape: Shape) -> RuntimeResult<Self> {
        Self::row_major(data, shape)
    }

    pub fn new(data: &'a mut [T], layout: StridedLayout) -> RuntimeResult<Self> {
        let required = layout.required_len()?;
        if data.len() < required {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "buffer shorter than layout reach")
                    .with_context("buffer_len", data.len().to_string())
                    .with_context("required_len", required.to_string()),
            );
        }
        Ok(Self {
            data: data.as_mut_ptr(),
            len: data.len(),
            layout,
            marker: PhantomData,
        })
    }

    pub fn row_major(data: &'a mut [T], shape: Shape) -> RuntimeResult<Self> {
        Self::new(data, StridedLayout::row_major(shape)?)
    }

    pub fn shape(&self) -> &Shape {
        self.layout.shape()
    }

    pub fn layout(&self) -> &StridedLayout {
        &self.layout
    }

    pub fn get(&self, index: &[usize]) -> RuntimeResult<&T> {
        let linear = self.layout.linear_index(index)?;
        if linear >= self.len {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "index resolved outside buffer"));
        }
        unsafe { Ok(&*self.data.add(linear)) }
    }

    pub fn get_mut(&mut self, index: &[usize]) -> RuntimeResult<&mut T> {
        let linear = self.layout.linear_index(index)?;
        if linear >= self.len {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "index resolved outside buffer"));
        }
        unsafe { Ok(&mut *self.data.add(linear)) }
    }

    pub fn subview_mut(self, start: &[usize], extents: &[usize]) -> RuntimeResult<Self> {
        let sublayout = self.layout.sublayout(start, extents)?;
        let required = sublayout.required_len()?;
        if self.len < required {
            return Err(RuntimeError::new(ErrorCode::InvalidArgument, "subview exceeds buffer"));
        }
        Ok(Self {
            data: self.data,
            len: self.len,
            layout: sublayout,
            marker: PhantomData,
        })
    }

    pub fn as_const(&self) -> ArrayView<'_, T> {
        let data = unsafe { std::slice::from_raw_parts(self.data, self.len) };
        ArrayView {
            data,
            layout: self.layout.clone(),
        }
    }

    pub fn into_const(self) -> ArrayView<'a, T> {
        let data = unsafe { std::slice::from_raw_parts(self.data, self.len) };
        ArrayView {
            data,
            layout: self.layout,
        }
    }
}
