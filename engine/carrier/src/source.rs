//! How a generated program makes the app's data source: with `Default` when its type has it, and
//! otherwise as the value of a unit struct.
use std::marker::PhantomData;

/// The type `T` of a data source, before there is one.
pub struct Of<T>(PhantomData<T>);

impl<T> Of<T> {
    #[allow(clippy::new_without_default)]
    pub fn new() -> Self {
        Self(PhantomData)
    }
}

/// `(&Of::<T>::new()).make(value)` finds this method first, and the one of [`Unit`] when `T` has
/// no `Default`.
pub trait Stateful<T, U> {
    fn make(&self, unit: U) -> T;
}

impl<T: Default, U> Stateful<T, U> for Of<T> {
    fn make(&self, _: U) -> T {
        T::default()
    }
}

pub trait Unit<T> {
    fn make<U: UnitStruct<T>>(&self, unit: U) -> T;
}

impl<T> Unit<T> for &Of<T> {
    fn make<U: UnitStruct<T>>(&self, unit: U) -> T {
        unit.value()
    }
}

#[diagnostic::on_unimplemented(
    message = "Exact cannot make a `{T}`, because it has fields and no `Default`",
    note = "write `#[derive(Default)]` on it, or implement `Default` to set up its state"
)]
pub trait UnitStruct<T> {
    fn value(self) -> T;
}

impl<T> UnitStruct<T> for T {
    fn value(self) -> T {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_source_starts_from_default_or_is_its_unit_struct() {
        #[derive(Debug, PartialEq)]
        struct Fixed;
        #[derive(Debug, PartialEq)]
        struct Counter(u32);
        impl Default for Counter {
            fn default() -> Self {
                Self(7)
            }
        }
        assert_eq!((&Of::<Fixed>::new()).make(Fixed), Fixed);
        assert_eq!((&Of::<Counter>::new()).make(()), Counter(7));
    }
}
