//! The sort of the crates below the engine. `exact-core` depends on no crate, so it compiles
//! `sort.rs` as a module of its own, and the engine crates take the sort from there.
#![no_std]
extern crate alloc;

mod sort;
pub use sort::{small_map, small_set, SmallSort};
