use hala_containers::{ArrayView, ArrayViewMut, LayoutCodec, Shape, ShapeCodec, StridedLayout, ViewCodec};

#[derive(Clone, Debug, PartialEq, Eq)]
struct EncodedShape(Vec<usize>);

#[derive(Clone, Debug, PartialEq, Eq)]
struct EncodedLayout {
    shape: Vec<usize>,
    strides: Vec<usize>,
    offset: usize,
}

#[derive(Clone, Debug, PartialEq, Eq)]
struct EncodedView<T> {
    layout: EncodedLayout,
    elements: Vec<T>,
}

struct ContractCodec;

impl ShapeCodec for ContractCodec {
    type Encoded = EncodedShape;

    fn encode_shape(shape: &Shape) -> Self::Encoded {
        EncodedShape(shape.extents().to_vec())
    }

    fn decode_shape(encoded: &Self::Encoded) -> hala_runtime::RuntimeResult<Shape> {
        Shape::new(encoded.0.clone())
    }
}

impl LayoutCodec for ContractCodec {
    type Encoded = EncodedLayout;

    fn encode_layout(layout: &StridedLayout) -> Self::Encoded {
        EncodedLayout {
            shape: layout.shape().extents().to_vec(),
            strides: layout.strides().to_vec(),
            offset: layout.offset(),
        }
    }

    fn decode_layout(encoded: &Self::Encoded) -> hala_runtime::RuntimeResult<StridedLayout> {
        let shape = Shape::new(encoded.shape.clone())?;
        StridedLayout::new(shape, encoded.strides.clone(), encoded.offset)
    }
}

impl<T: Clone> ViewCodec<T> for ContractCodec {
    type Encoded = EncodedView<T>;

    fn encode(layout: &StridedLayout, elements: &[T]) -> Self::Encoded {
        EncodedView {
            layout: EncodedLayout {
                shape: layout.shape().extents().to_vec(),
                strides: layout.strides().to_vec(),
                offset: layout.offset(),
            },
            elements: elements.to_vec(),
        }
    }
}

#[test]
fn shape_codec_roundtrips_contract_metadata() {
    let shape = Shape::new(vec![2, 3, 4]).unwrap();
    let encoded = ContractCodec::encode_shape(&shape);
    let decoded = ContractCodec::decode_shape(&encoded).unwrap();
    assert_eq!(decoded, shape);
}

#[test]
fn layout_codec_roundtrips_contract_metadata() {
    let layout = StridedLayout::new(Shape::new(vec![2, 3]).unwrap(), vec![5, 1], 2).unwrap();
    let encoded = ContractCodec::encode_layout(&layout);
    let decoded = ContractCodec::decode_layout(&encoded).unwrap();
    assert_eq!(decoded, layout);
}

#[test]
fn view_codec_is_encode_only_metadata_seam() {
    let data = [0_i32, 1, 2, 3, 4, 5];
    let view = ArrayView::row_major(&data, Shape::new(vec![2, 3]).unwrap()).unwrap();
    let subview = view.subview(&[0, 1], &[2, 2]).unwrap();
    let encoded = ContractCodec::encode(subview.layout(), &data);

    assert_eq!(
        encoded,
        EncodedView {
            layout: EncodedLayout {
                shape: vec![2, 2],
                strides: vec![3, 1],
                offset: 1,
            },
            elements: data.to_vec(),
        }
    );
}

#[test]
fn mutable_subview_preserves_parent_stride_contract() {
    let mut data = [0_i32, 1, 2, 3, 4, 5];
    let snapshot = data.to_vec();
    let view = ArrayViewMut::row_major(&mut data, Shape::new(vec![2, 3]).unwrap()).unwrap();
    let subview = view.subview_mut(&[0, 1], &[2, 2]).unwrap();
    let encoded = ContractCodec::encode(subview.layout(), &snapshot);

    assert_eq!(encoded.layout.strides, vec![3, 1]);
    assert_eq!(encoded.layout.offset, 1);
}
