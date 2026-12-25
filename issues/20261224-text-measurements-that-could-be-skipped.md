# Text measurements that could be skipped

**Status** Open · 2026-12-24

**Systems** The fast paths (`layout/flex/src/simple_inline`, `layout/api/src/job/cold.rs`), the leaf
(`engine/core-layout/src/leaf.rs`), text hosts

**Related** LLP 1186.001

The fast paths ask a text for its minimum width only where its box may be narrower than the
unwrapped text. The counts below are of first layouts: the 78 benchmark trees ask 17,779
measurements in all, and the 86 trees of real pages 21,391.

## The minimum of a text that wraps between words

842 measurements on the benchmark trees, 761 of them in the feeds, and 835 on the pages. A flex item
gets less room than its text needs unwrapped, so the line asks for the text's minimum width, and then
measures the text at the width it gets. The second answer would do for both if every line of it fits:
the longest word is then no wider than the item.

A host's answer does not show that. Where a word is wider than the item, a host may break inside the
word, and the lines fit then too. The minimum would have been the whole word, and the item too
narrow. A host would have to report with each measurement at a width whether it broke inside a word.
A text with `overflow-wrap: break-word` would need that report on every host.

The unwrapped width is asked first, and is of no use to the item where the text does not fit. Asking
for the minimum first would save one measurement for each of these texts, and cost one more for each
text that fits. A wrong guess costs a measurement and never moves a box, so an estimate from the text's
length and font size would do. The captured trees hold widths and no text, so they cannot test one.

## Both widths of a text in one question

A host is asked for a text's unwrapped width and for its minimum width in two calls. In the source at
597fc8c743, no platform host reuses the first shaping for the second. For one text in one style that
wraps, they do this:

| Host | Unwrapped width | Minimum width |
|---|---|---|
| iOS, `TextMeasureTypography.swift` | one `size(withAttributes:)` | a typesetter for the words, then a layout |
| macOS, `Text.swift`, and the engine worker, `CoreTextMeasure.swift` | one `CTLine` | a typesetter for the words, then that line again, then a frame |
| Apple's canvas product, `min_content.rs` | one call | a call for each word, then a layout |
| Android, `Native.kt` | one pass over the line | `getDesiredWidth` for each word, then the line again, then a `StaticLayout` |
| Linux, `desktop/text.rs` | one `pango::Layout` | another one |
| Windows, `labels.rs` | one `IDWriteTextLayout` | another one |
| Terminal, `measure.rs` | counts columns | counts columns, and shapes nothing |

Caches on iOS, on Android and in the engine worker keep a separate answer for the minimum. Linux keeps
both widths of a list's label of up to 128 bytes, each after its own layout.

Two changes could save shapings:

- **Skip the last layout.** On Apple hosts and Android the words give the minimum. The layout after them
  gives its height and baseline, which the leaves in `engine/core-layout/src/leaf.rs` and
  `leaf/button.rs` do not read. This changes no interface. Other readers of a min-content answer are
  not checked.
- **Answer both widths in one call.** Apple's typesetter and DirectWrite's `DetermineMinWidth` could.
  Most texts are asked for their unwrapped width alone, so the layout would have to say when it may need
  the minimum too.

Neither is measured. A platform's own cache can make the second shaping cheaper, so time both questions
on a device first.

## Android's minimum from the words alone

Closed on 2026-12-25 as a speed idea. `measure` in `android/hybrid/app/src/main/java/exact/android/Native.kt`
finds the longest word and then lays the text out at that width. Leaving the layout out would save 13.0%
of the text time in the first layouts of the app screens. Almost all of that is on two screens:

| App screen | Measurements | Minimum widths | Share of text time saved |
|---|---:|---:|---:|
| `dispatch/pins-phone` | 21 | 1 | 28.1% |
| `dispatch/chat-desktop` | 1,399 | 34 | 27.9% |
| `shelf/home-desktop` | 27 | 4 | 5.6% |
| `shelf/discover-desktop` | 31 | 4 | 5.5% |
| `shelf/stats-desktop` | 48 | 4 | 4.2% |
| every other screen of `dispatch`, `fieldnotes`, `messages` and `shelf` | | 0 | 0% |

No resize asks for a minimum width. The screens' `+flex` forms give the same numbers.

The shares are estimates. The number of words in a text is taken from its width, and the times are those
of Android's text code in a desktop JVM (Robolectric), not on a device. One leaf of `dispatch`, 170 px
wide with a minimum of 170 px, is left out because its box looks like that of the search field.

The words alone also give another width than today's in 144 of 784 combinations of text, size, spacing
and density, so the change would move boxes.

## Android's minimum of a text with a URL is too wide

`longestWordPx` in the same file ends a word after the slash that follows a host name. `StaticLayout`
breaks before that slash. At 16 px and density 1, `https://example.com/` is 155 px wide, and
`https://example.com` 148 px. A layout of `https://example.com/releases/2026/december` has the same three
lines at both widths:

    https://example.com
    /releases/2026
    /december

A text that is only this URL gets 148 px, because its layout at 155 px reports its widest line. In "Read
the notes at https://example.com/releases/2026/december before you update the app" another line fills
the 155 px, so the minimum is 155 px, although no word breaks at 148 px either. A box as wide as its
minimum is then 7 px too wide. Ending the word before the slash, as `StaticLayout` does, would correct it.

## The baseline of a text whose width and height are given

36 measurements in first layouts of the benchmark trees, up to three a tree. No box depends on the
text's size, but its layout carries its baselines and how far its lines stick out, so the text is
measured. A text area that fills its column, as in `fieldnotes/home-desktop`, is measured again on
every resize for this reason. Nothing in that tree reads its baseline.

To skip these, a layout would ask for a baseline and the overflow only when something reads them.
Every reader would then need the text's host.
