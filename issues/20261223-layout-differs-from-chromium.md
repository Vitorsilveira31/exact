# Grid-lanes layouts that differ from Chromium in both solvers

**Status** Open · 2026-12-23

**Systems** Layout (`layout/grid/src/lanes.rs`)

**Related** LLP 1186

The cold and general solvers agree on each case. Chromium 156 differs from them.

- [ ] A fixed track grows to its items when the container's size in the grid axis is not definite.
  With `grid-template-rows: 20px` and an item that holds a 50px by 10px block, the row is 20px
  tall in Chromium. Here it is 50px: the item's inline size also stands in for its block size.
  With `grid-template-columns: 20px` in a flex row, and a 50px wide item, the container is 20px
  wide in Chromium and 50px here.
- [ ] Text in a row lane does not wrap. In a container 100px wide with `grid-template-rows: 20px`,
  text whose words fill 200px is 100px wide in Chromium and 200px here.
- [ ] An absolutely positioned child ignores `right` and `bottom`. With both at 0 in a 100px square
  container, a 10px square child is at (90, 90) in Chromium. Here it is at (0, 0).

A percentage `left` or `right` of a relatively positioned item differs by choice. Chromium resolves
it against the container's width, but resolves the item's `width` against its lane. Here both use the
lane, which is the item's containing block in that axis (CSS Grid 3 §4.4).
