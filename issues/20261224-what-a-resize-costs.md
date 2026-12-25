# What a resize costs, and what was tried

**Status** Open · 2026-12-24

**Systems** Incremental layout (`layout/api/src/fragment.rs`, `layout/api/src/space.rs`), the block fast path

**Related** LLP 1186.001

Two ideas were examined and not built. The numbers are instructions of one resize of
`dev-eloquent/page-phone` (150 boxes, all of them laid out, 489,000 in all).

- **Releasing a whole layout at once.** After the commit the old layout goes box by box, about 146
  instructions a box, 4.5% in all. Boxes are shared: the new layout takes over unchanged subtrees, and
  caches, receipts, bookmarks and child lists hold boxes too. To drop a layout whole, about 30 places
  that take a reference would have to count the ones from outside it, and one left over means going box
  by box after all. The spaces, lines and long lists that the boxes hold must be released one by one in
  any case. It saves less than 4.5%, only where every box is laid out, and a wrong count frees a box
  that is still in use.
- **Taking the sibling's space.** Most childless boxes are asked in the space of the box before, and
  each is packed and looked up again. A prototype passed the last space on where nothing in it changed.
  It saved 0.7% here and cost 0.4% on `dev-article/page-desktop`, because the comparison costs about
  half of what it saves.
