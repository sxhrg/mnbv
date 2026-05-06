use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct SlotKey {
    index: usize,
    generation: u64,
}

impl SlotKey {
    pub fn index(self) -> usize {
        self.index
    }

    pub fn generation(self) -> u64 {
        self.generation
    }
}

#[derive(Clone, Debug)]
struct Slot<T> {
    generation: u64,
    retired: bool,
    value: Option<T>,
}

/// Generational slot storage that keeps handles stable across removals/reuse.
#[derive(Clone, Debug)]
pub struct StableSlotMap<T> {
    slots: Vec<Slot<T>>,
    free: Vec<usize>,
    len: usize,
}

impl<T> StableSlotMap<T> {
    pub fn new() -> Self {
        Self {
            slots: Vec::new(),
            free: Vec::new(),
            len: 0,
        }
    }

    pub fn len(&self) -> usize {
        self.len
    }

    pub fn is_empty(&self) -> bool {
        self.len == 0
    }

    pub fn insert(&mut self, value: T) -> SlotKey {
        if let Some(index) = self.free.pop() {
            let slot = &mut self.slots[index];
            debug_assert!(slot.value.is_none());
            slot.value = Some(value);
            self.len += 1;
            return SlotKey {
                index,
                generation: slot.generation,
            };
        }

        let index = self.slots.len();
        self.slots.push(Slot {
            generation: 0,
            retired: false,
            value: Some(value),
        });
        self.len += 1;
        SlotKey {
            index,
            generation: 0,
        }
    }

    pub fn contains_key(&self, key: SlotKey) -> bool {
        self.slots
            .get(key.index)
            .is_some_and(|slot| slot.generation == key.generation && slot.value.is_some())
    }

    pub fn get(&self, key: SlotKey) -> RuntimeResult<&T> {
        let slot = self.validate_slot(key)?;
        Ok(slot.value.as_ref().expect("validated slot must be occupied"))
    }

    pub fn get_mut(&mut self, key: SlotKey) -> RuntimeResult<&mut T> {
        let slot = self.validate_slot_mut(key)?;
        Ok(slot.value.as_mut().expect("validated slot must be occupied"))
    }

    pub fn remove(&mut self, key: SlotKey) -> RuntimeResult<T> {
        let (value, recycled) = {
            let slot = self.validate_slot_mut(key)?;
            let value = slot.value.take().expect("validated slot must be occupied");
            let recycled = Self::advance_generation(slot);
            (value, recycled)
        };

        self.len -= 1;
        if recycled {
            self.free.push(key.index);
        }
        Ok(value)
    }

    pub fn clear(&mut self) {
        self.free.clear();
        for (index, slot) in self.slots.iter_mut().enumerate() {
            if slot.value.take().is_some() {
                if Self::advance_generation(slot) {
                    self.free.push(index);
                }
                continue;
            }

            if !slot.retired {
                self.free.push(index);
            }
        }
        self.len = 0;
    }

    pub fn iter(&self) -> impl Iterator<Item = (SlotKey, &T)> + '_ {
        self.slots.iter().enumerate().filter_map(|(index, slot)| {
            slot.value.as_ref().map(|value| {
                (
                    SlotKey {
                        index,
                        generation: slot.generation,
                    },
                    value,
                )
            })
        })
    }

    fn validate_slot(&self, key: SlotKey) -> RuntimeResult<&Slot<T>> {
        let slot = self.slots.get(key.index).ok_or_else(|| {
            RuntimeError::new(ErrorCode::InvalidArgument, "slot key index out of bounds")
                .with_context("index", key.index.to_string())
                .with_context("generation", key.generation.to_string())
        })?;

        if slot.generation != key.generation {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "slot key generation mismatch")
                    .with_context("index", key.index.to_string())
                    .with_context("expected_generation", slot.generation.to_string())
                    .with_context("provided_generation", key.generation.to_string()),
            );
        }

        if slot.value.is_none() {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "slot key points to a vacant slot")
                    .with_context("index", key.index.to_string())
                    .with_context("generation", key.generation.to_string()),
            );
        }

        Ok(slot)
    }

    fn validate_slot_mut(&mut self, key: SlotKey) -> RuntimeResult<&mut Slot<T>> {
        let slot = self.slots.get_mut(key.index).ok_or_else(|| {
            RuntimeError::new(ErrorCode::InvalidArgument, "slot key index out of bounds")
                .with_context("index", key.index.to_string())
                .with_context("generation", key.generation.to_string())
        })?;

        if slot.generation != key.generation {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "slot key generation mismatch")
                    .with_context("index", key.index.to_string())
                    .with_context("expected_generation", slot.generation.to_string())
                    .with_context("provided_generation", key.generation.to_string()),
            );
        }

        if slot.value.is_none() {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "slot key points to a vacant slot")
                    .with_context("index", key.index.to_string())
                    .with_context("generation", key.generation.to_string()),
            );
        }

        Ok(slot)
    }

    fn advance_generation(slot: &mut Slot<T>) -> bool {
        match slot.generation.checked_add(1) {
            Some(next) => {
                slot.generation = next;
                true
            }
            None => {
                slot.retired = true;
                false
            }
        }
    }
}

impl<T> Default for StableSlotMap<T> {
    fn default() -> Self {
        Self::new()
    }
}

#[cfg(test)]
mod tests {
    use super::{Slot, SlotKey, StableSlotMap};

    #[test]
    fn generation_overflow_retires_the_slot_instead_of_reusing_it() {
        let mut slots = StableSlotMap {
            slots: vec![Slot {
                generation: u64::MAX,
                retired: false,
                value: Some("retired-on-remove"),
            }],
            free: Vec::new(),
            len: 1,
        };

        let key = SlotKey {
            index: 0,
            generation: u64::MAX,
        };
        assert_eq!(slots.remove(key).unwrap(), "retired-on-remove");
        assert!(slots.free.is_empty());
        assert!(slots.slots[0].retired);

        let new_key = slots.insert("fresh-slot");
        assert_eq!(new_key.index(), 1);
    }
}
