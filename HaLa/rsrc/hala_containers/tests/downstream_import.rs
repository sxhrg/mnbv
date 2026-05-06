use hala_containers::{ArrayView, RingQueue, Shape, SmallBuffer, StableSlotMap};

#[test]
fn downstream_module_can_import_container_contracts() {
    let data = [1_i32, 2, 3, 4];
    let view = ArrayView::from_slice_row_major(&data, Shape::new(vec![2, 2]).unwrap()).unwrap();
    assert_eq!(*view.get(&[1, 0]).unwrap(), 3);

    let mut queue = RingQueue::with_capacity(2).unwrap();
    queue.push_back(7).unwrap();
    queue.push_back(9).unwrap();
    assert_eq!(queue.pop_front(), Some(7));

    let mut slots = StableSlotMap::new();
    let key = slots.insert(view.shape().element_count());
    assert_eq!(*slots.get(key).unwrap(), 4);

    let mut buffer = SmallBuffer::<usize, 2>::new();
    buffer.push(1);
    buffer.push(2);
    buffer.push(3);
    assert_eq!(buffer.as_slice(), &[1, 2, 3]);
}
