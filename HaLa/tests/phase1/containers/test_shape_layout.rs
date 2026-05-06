use hala_containers::{
    ArrayView, ArrayViewMut, LayoutCodec, RingQueue, Shape, ShapeCodec, SmallBuffer, StableSlotMap,
    StridedLayout, ViewCodec,
};
use hala_runtime::ErrorCode;

#[test]
fn valid_and_invalid_shapes_are_reported() {
    let scalar = Shape::scalar();
    assert_eq!(scalar.rank(), 0);
    assert_eq!(scalar.element_count(), 1);

    let shape = Shape::new(vec![2, 3, 4]).unwrap();
    assert_eq!(shape.rank(), 3);
    assert_eq!(shape.extents(), &[2, 3, 4]);
    assert_eq!(shape.element_count(), 24);

    let err = Shape::new(vec![2, 0, 4]).unwrap_err();
    assert_eq!(err.code(), ErrorCode::InvalidArgument);

    let overflow = Shape::new(vec![usize::MAX, 2]).unwrap_err();
    assert_eq!(overflow.code(), ErrorCode::InvalidArgument);
}

#[test]
fn row_major_stride_derivation_and_contiguity_hold() {
    let shape = Shape::new(vec![2, 3, 4]).unwrap();
    let layout = StridedLayout::row_major(shape.clone()).unwrap();
    assert_eq!(layout.strides(), &[12, 4, 1]);
    assert!(layout.is_contiguous_row_major());
    assert_eq!(layout.required_len().unwrap(), shape.element_count());

    let non_contiguous = StridedLayout::new(shape, vec![16, 4, 1], 0).unwrap();
    assert!(!non_contiguous.is_contiguous_row_major());
}

#[test]
fn row_major_stride_derivation_rejects_overflow_and_offset_contiguity() {
    let overflow = hala_containers::row_major_strides(&[usize::MAX, 2]).unwrap_err();
    assert_eq!(overflow.code(), ErrorCode::InvalidArgument);

    let shape = Shape::new(vec![2, 3, 4]).unwrap();
    let strides = hala_containers::row_major_strides(shape.extents()).unwrap();
    let offset_layout = StridedLayout::new(shape, strides, 1).unwrap();
    assert!(!offset_layout.is_contiguous_row_major());
}

#[test]
fn indexing_and_bounds_failures_are_checked() {
    let shape = Shape::new(vec![2, 3]).unwrap();
    let layout = StridedLayout::row_major(shape).unwrap();
    let data = [10, 11, 12, 13, 14, 15];
    let view = ArrayView::new(&data, layout).unwrap();

    assert_eq!(*view.get(&[1, 2]).unwrap(), 15);

    let err = view.get(&[2, 0]).unwrap_err();
    assert_eq!(err.code(), ErrorCode::InvalidArgument);

    let rank_err = view.get(&[1]).unwrap_err();
    assert_eq!(rank_err.code(), ErrorCode::InvalidArgument);
}

#[test]
fn slicing_and_subview_indexing_are_correct() {
    let shape = Shape::new(vec![3, 4]).unwrap();
    let layout = StridedLayout::row_major(shape).unwrap();
    let data: Vec<i32> = (0..12).collect();
    let view = ArrayView::new(&data, layout).unwrap();

    let sub = view.subview(&[1, 1], &[2, 2]).unwrap();
    assert_eq!(sub.shape().extents(), &[2, 2]);
    assert_eq!(*sub.get(&[0, 0]).unwrap(), 5);
    assert_eq!(*sub.get(&[1, 1]).unwrap(), 10);
}

#[test]
fn slicing_with_parent_offset_tracks_required_len_and_indexing() {
    let shape = Shape::new(vec![3, 4]).unwrap();
    let layout = StridedLayout::new(shape, vec![4, 1], 2).unwrap();
    let data: Vec<i32> = (0..20).collect();
    let view = ArrayView::new(&data, layout).unwrap();

    assert_eq!(*view.get(&[0, 0]).unwrap(), 2);
    assert_eq!(view.layout().required_len().unwrap(), 14);

    let sub = view.subview(&[1, 1], &[2, 2]).unwrap();
    assert_eq!(sub.layout().offset(), 7);
    assert_eq!(sub.layout().required_len().unwrap(), 13);
    assert_eq!(*sub.get(&[0, 0]).unwrap(), 7);
    assert_eq!(*sub.get(&[1, 1]).unwrap(), 12);
}

#[test]
fn subview_bounds_and_buffer_validation_are_enforced() {
    let shape = Shape::new(vec![3, 4]).unwrap();
    let layout = StridedLayout::row_major(shape.clone()).unwrap();
    let data: Vec<i32> = (0..11).collect();
    let view = ArrayView::new(&data, layout).unwrap_err();
    assert_eq!(view.code(), ErrorCode::InvalidArgument);

    let full_data: Vec<i32> = (0..12).collect();
    let full_view = ArrayView::row_major(&full_data, shape).unwrap();
    let err = full_view.subview(&[2, 3], &[1, 2]).unwrap_err();
    assert_eq!(err.code(), ErrorCode::InvalidArgument);
}

#[test]
fn mutable_view_respects_single_borrow_and_updates_elements() {
    let shape = Shape::new(vec![2, 3]).unwrap();
    let mut data = [0, 1, 2, 3, 4, 5];
    let mut view = ArrayViewMut::row_major(&mut data, shape).unwrap();

    {
        let const_view = view.as_const();
        assert_eq!(*const_view.get(&[1, 1]).unwrap(), 4);
    }

    {
        let cell = view.get_mut(&[1, 1]).unwrap();
        *cell = 99;
    }
    assert_eq!(*view.get(&[1, 1]).unwrap(), 99);

    {
        let const_view = view.as_const();
        assert_eq!(*const_view.get(&[1, 1]).unwrap(), 99);
    }

    let sub = view.subview_mut(&[0, 1], &[2, 2]).unwrap();
    let const_sub = sub.into_const();
    assert_eq!(*const_sub.get(&[1, 0]).unwrap(), 99);
    assert_eq!(*const_sub.get(&[1, 1]).unwrap(), 5);
}

#[test]
fn layout_codec_boundary_can_roundtrip_metadata() {
    #[derive(Clone)]
    struct RoundTripCodec;

    impl LayoutCodec for RoundTripCodec {
        type Encoded = (Vec<usize>, Vec<usize>, usize);

        fn encode_layout(layout: &StridedLayout) -> Self::Encoded {
            (
                layout.shape().extents().to_vec(),
                layout.strides().to_vec(),
                layout.offset(),
            )
        }

        fn decode_layout(encoded: &Self::Encoded) -> hala_runtime::RuntimeResult<StridedLayout> {
            let (extents, strides, offset) = encoded;
            StridedLayout::new(Shape::new(extents.clone())?, strides.clone(), *offset)
        }
    }

    let layout = StridedLayout::new(Shape::new(vec![2, 3]).unwrap(), vec![4, 1], 2).unwrap();
    let encoded = RoundTripCodec::encode_layout(&layout);
    let decoded = RoundTripCodec::decode_layout(&encoded).unwrap();
    assert_eq!(decoded, layout);
}

#[test]
fn shape_codec_boundary_can_roundtrip_metadata() {
    #[derive(Clone)]
    struct RoundTripCodec;

    impl ShapeCodec for RoundTripCodec {
        type Encoded = Vec<usize>;

        fn encode_shape(shape: &Shape) -> Self::Encoded {
            shape.extents().to_vec()
        }

        fn decode_shape(encoded: &Self::Encoded) -> hala_runtime::RuntimeResult<Shape> {
            Shape::new(encoded.clone())
        }
    }

    let shape = Shape::new(vec![2, 3, 4]).unwrap();
    let encoded = RoundTripCodec::encode_shape(&shape);
    let decoded = RoundTripCodec::decode_shape(&encoded).unwrap();
    assert_eq!(decoded, shape);
}

#[test]
fn view_codec_boundary_is_encode_only_metadata_seam() {
    #[derive(Clone, Debug, PartialEq, Eq)]
    struct EncodedView<T> {
        shape: Vec<usize>,
        strides: Vec<usize>,
        offset: usize,
        elements: Vec<T>,
    }

    #[derive(Clone)]
    struct SnapshotCodec;

    impl<T: Clone> ViewCodec<T> for SnapshotCodec {
        type Encoded = EncodedView<T>;

        fn encode(layout: &StridedLayout, elements: &[T]) -> Self::Encoded {
            EncodedView {
                shape: layout.shape().extents().to_vec(),
                strides: layout.strides().to_vec(),
                offset: layout.offset(),
                elements: elements.to_vec(),
            }
        }
    }

    fn encode_only<C: ViewCodec<i32>>(view: &ArrayView<'_, i32>, elements: &[i32]) -> C::Encoded {
        C::encode(view.layout(), elements)
    }

    let data = [0, 1, 2, 3, 4, 5];
    let view = ArrayView::row_major(&data, Shape::new(vec![2, 3]).unwrap()).unwrap();
    let subview = view.subview(&[0, 1], &[2, 2]).unwrap();
    let encoded = encode_only::<SnapshotCodec>(&subview, &data);

    assert_eq!(
        encoded,
        EncodedView {
            shape: vec![2, 2],
            strides: vec![3, 1],
            offset: 1,
            elements: data.to_vec(),
        }
    );
}

#[test]
fn compile_only_downstream_import_works() {
    fn consume_view(view: ArrayView<'_, f32>) -> usize {
        view.shape().element_count()
    }

    let data = [1.0f32, 2.0, 3.0, 4.0];
    let view = ArrayView::row_major(&data, Shape::new(vec![2, 2]).unwrap()).unwrap();
    assert_eq!(consume_view(view), 4);
}

#[test]
fn ring_queue_capacity_and_fifo_wraparound_are_frozen() {
    let invalid = RingQueue::<i32>::with_capacity(0).unwrap_err();
    assert_eq!(invalid.code(), ErrorCode::InvalidArgument);

    let mut queue = RingQueue::with_capacity(3).unwrap();
    queue.push_back(1).unwrap();
    queue.push_back(2).unwrap();
    queue.push_back(3).unwrap();
    assert!(queue.is_full());
    assert_eq!(queue.front(), Some(&1));
    assert_eq!(queue.back(), Some(&3));

    let full = queue.push_back(4).unwrap_err();
    assert_eq!(full.code(), ErrorCode::InvalidState);

    assert_eq!(queue.pop_front(), Some(1));
    queue.push_back(4).unwrap();

    assert_eq!(queue.pop_front(), Some(2));
    assert_eq!(queue.pop_front(), Some(3));
    assert_eq!(queue.pop_front(), Some(4));
    assert_eq!(queue.pop_front(), None);
}

#[test]
fn stable_slot_map_invalidates_stale_keys_and_reuses_slots() {
    let mut slots = StableSlotMap::new();

    let first = slots.insert(String::from("alpha"));
    let second = slots.insert(String::from("beta"));
    assert_eq!(slots.len(), 2);
    assert_eq!(slots.get(first).unwrap(), "alpha");

    *slots.get_mut(second).unwrap() = String::from("gamma");
    assert_eq!(slots.remove(first).unwrap(), "alpha");
    assert!(!slots.contains_key(first));

    let stale = slots.get(first).unwrap_err();
    assert_eq!(stale.code(), ErrorCode::InvalidArgument);

    let reused = slots.insert(String::from("delta"));
    assert_eq!(reused.index(), first.index());
    assert_ne!(reused.generation(), first.generation());
    assert_eq!(slots.get(reused).unwrap(), "delta");
    assert_eq!(slots.get(second).unwrap(), "gamma");

    let live_entries: Vec<_> = slots.iter().map(|(key, value)| (key.index(), value.clone())).collect();
    assert_eq!(live_entries.len(), 2);
    assert!(live_entries.iter().any(|(index, value)| *index == reused.index() && value == "delta"));
    assert!(live_entries.iter().any(|(index, value)| *index == second.index() && value == "gamma"));
}

#[test]
fn small_buffer_inline_then_spill_semantics_are_frozen() {
    let mut buffer = SmallBuffer::<i32, 2>::new();
    assert!(buffer.is_empty());
    assert!(buffer.is_inline());
    assert_eq!(buffer.capacity(), 2);

    buffer.push(10);
    buffer.push(20);
    assert!(buffer.is_inline());
    assert_eq!(buffer.as_slice(), &[10, 20]);

    *buffer.get_mut(1).unwrap() = 25;
    assert_eq!(buffer.as_slice(), &[10, 25]);

    buffer.push(30);
    assert!(!buffer.is_inline());
    assert_eq!(buffer.as_slice(), &[10, 25, 30]);
    assert_eq!(buffer.get(2), Some(&30));

    *buffer.get_mut(2).unwrap() = 35;
    assert_eq!(buffer.pop(), Some(35));
    assert_eq!(buffer.as_slice(), &[10, 25]);

    buffer.clear();
    assert!(buffer.is_empty());
    assert_eq!(buffer.pop(), None);
}
