# LLP 1070: Nested and horizontal virtualized lists

**Type:** RFC
**Status:** Implemented in part, 2026-12-28
**Systems:** Windowed lists, layout, the web window, the test runner
**Related:** LLP 1172.002, LLP 1172.002.001, LLP 1070.000
**Scope:** A virtualized list that runs from left to right builds only the items near its port. The public text for a virtualized list inside another list's row (N1 to N6) is pending.

## Properties

| Id | Statement | Check | Status |
|---|---|---|---|
| `1070/strip-window` | A strip of 2,000 items mounts fewer than 20 of them at its start, middle and end, each where a strip that builds them all puts it (H2). | `cargo test -p exact-core-plan --lib a_strip_mounts_only_the_items_near_the_port` | holds |
| `1070/strip-anchor` | On the way back from a jump, measuring an unequal item moves the item under the finger by at most half a point (H3). | `cargo test -p exact-core-plan --lib unequal_items_stay_under_the_finger_on_the_way_back` | holds |

## H2. A horizontal list is a flex row

```contract
list virtualized=true display="flex" height=96 gap=8 estimated-item-width=96:
  for photo in photos key=photo.id:
    image photo.thumb width=96 height=96 alt=photo.caption
```

`display="flex"` makes a virtualized list one row that scrolls sideways, as
[CSS lays out a flex container](https://www.w3.org/TR/css-flexbox-1/). `height`
is a number of points, literal or computed: the tallest mounted item cannot give
it, because the mounted items change with every scroll. `estimated-item-width`
stands for the width of an item that has not been measured.

A window does not take a wrapping or reversed row, right-to-left flow or
`reorderdrop`. An item's own width can be `100%` of the port, and no other share
of it, because an item stands in a wrapper that fits it.

## H3. One window for both axes

The size index is a list of extents along the scroll, whichever axis that is.
Only two places know the axis. `Session::list_port` gives the window a port with
its sides exchanged, and `Options::size_edge` names the side of a row's frame
that the index records. The window, the anchor, both reached edges, pinned rows,
reveals and the placement at the end have no second path.

A keyed reveal takes its edge from `inline`, whose default is `nearest`. `block`
names the edge of a vertical list. On the web, a reveal first builds the item and
puts it in its measured place. Then it calls the item's own `scrollIntoView` with
the arguments that the app gave, so scroll padding, scroll margins and the
scrollers around the strip count as for any element.

## H4. The gap belongs to the index

Every extent in the index includes the gap that follows it, and the length of the
list leaves out the last one. As in CSS, an item without width keeps its gap, and
one with `display="none"` takes none. The index records which items have no box,
since a width of zero does not tell. A change of the gap keeps the measured
widths and the item under the finger.

A product build has no horizontal windows, so its index has no field for the gap.

## H5. The web

The page's window script reads and writes one axis. A page with a horizontal list
gets the same script with each vertical property replaced by the list's own
(`ACROSS` in `web/src/list_window.rs`). Other pages keep the script they had.

An item stands in an absolutely positioned slot, which is a flex row of its own.
Some lists keep all their items in the page, where `content-visibility` skips
those out of view:

- a list with `scroll-snap-type`, because a browser stops only at an element that exists
- an item whose width, margin or padding is a percentage
- an item that grows, has a `flex-basis` or aligns to a shared baseline
- an item with an `order` or an automatic margin, which moves its siblings. The
  test runner builds every item of a strip with an `order` too.

## H6. The hosts

The web and the test runner window a horizontal list. iOS, macOS, Android and
Linux refuse it in `exact check` as `list.window-axis`, whose repair says what
works there. Windows refuses the property `estimated-item-width`. The scroll
views and accessibility trees of these hosts still place a windowed row by its
vertical offset.
