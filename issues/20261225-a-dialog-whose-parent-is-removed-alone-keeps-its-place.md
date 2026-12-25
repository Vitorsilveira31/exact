# A dialog whose parent is removed without it can keep its place

**Status** Open · 2026-12-25

**Systems** Layout (`engine/core-layout/src/unmount.rs`)

**Related** LLP 1190

`Turn::remove` takes one box away and leaves its children without a parent. A dialog or popover among
them can keep the place it had, where a fresh layout of the same boxes puts it elsewhere. In 17 of 3,000
generated sequences of turns (`engine/core-layout/tests/generated`) a box ends wrong, each time this way.
The 96 sequences that the test runs do not meet it.

No app reaches this: the engine removes a box with everything in it.
