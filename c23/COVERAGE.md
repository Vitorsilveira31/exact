# Exact 3 coverage

The branch starts from expo/exact revision 99e8b898b2. There are 42
top-level app.contract files under apps/. ChronoBounce, Plant Life and
Vector Swarm front game surfaces and are outside this port. Nested test
fixtures are separate from these 39 apps.

**39 of 39** apps compile and construct a tree. The C tests exercise each
of these directly from its original Contract.

| App | Checks |
| --- | --- |
| studio | Card grid, periodic refresh, selection, JSON edits and refusal handling against test responses |
| apple-gestures | Directional swipes, transforms, hold and drag, detents, reorder and cross-list drops |
| stocktake | Scan and count labels, persist changes, copy reports and validate input |
| badge | Zoom, rotate, drag, crop, cancel, apply and reset the original Midnight design |
| frame | Camera permissions, original sample, color picker, timer, grid and retake with simulated devices |
| navigation-forms | Cold links, validation, per-visit drafts, discarded edits, settings, PATCH and refresh after retry |
| koma | Single capture request, consent failure and success through synthetic display results |
| sentry | Local checkout envelopes, display timing, errors, anonymous messages, feedback linkage and failed sends |
| form-check | Bundled form, preview, read and notice with a separate reference pane |
| reading-room | Private local pages, tabs, focus, visibility, floating pane and snapshot controls |
| live-video | Synthetic MJPEG stream, pause and resume, errors, pointer events and fallback without an input relay |
| surface-terminal | Independent 10,000-line panes, scroll, zoom, measurement and fifth-pane refusal |
| web-fixture | Original SVG assets, metadata, filter, cart, form validation and packing feed |
| notes | Nested routes, offline failures, draft recovery, PATCH, pinning and discard confirmation |
| local-chat | Local catalogue, review, streamed responses, cancellation, history, Markdown and export with test responses |
| chat | Local conversation JSON, attachment inspection, read mode, starred messages, search, keyboard, export and line selection |
| player | Local media selection, seek, audio and video events, repeat, reorder, shuffle, undo, redo and M3U8 export |
| sdui-demo | Local X3RS screens, mortgage, quiz, client scratchpad, math, diagram and sandbox preview |
| fieldbook | Note editing, autosave and draft recovery, private library, preview, filtering, timer and archive |
| files | Read a selected directory, sort entries, move focus and preview text and images |
| sheet | Stock.tsv and local CSV input, formula recalculation, sorting, navigation, editing, undo, redo and export |
| shop | Browse and paginate the catalog, filter search results, choose a finish and change basket quantities |
| caltrain | Timetable and countdown, station search, material choices, route changes, alerts and card selection |
| duo-lab | Seven tabs, fold and resize, article selection, keyboard focus and commit, draft retention, modal sheets and geometry |
| hello | Text content and tree size |
| forma-starter | Four controls and the action count |
| apple-alerts | Confirmation, dismissal, cancel prevention and modal actions |
| apple-appearance | Scheme changes, hover and pointer events |
| apple-fields | Keyboard type, placeholders and placeholder colors |
| apple-images | Asset, load and error events, repointing, cache and removal |
| apple-list | Paging, delayed search, stale responses and closing search |
| apple-navigation | Internal links, back, sheets, detents, chrome and safe area changes |
| apple-tabs | Typed responses, product detail, tab history and cover |
| apple-text | Line clamp, decoration, height and snapping |
| apple-vectors | Stroke changes, disabled action and independent state |
| process-identity | Local source, refresh and result handling |
| product-tabs | Tab selection, reload and delete confirmation |
| surface-meter | Taps, level, pinch physics, clamping and zoom rounding |
| tier2-text | Styled text and changes of width |

Passing a behavior check does not imply pixel equality. The native hosts
use platform controls, metrics and symbols. The Web host uses DOM and
the upstream CSS assets for alerts and modal routes. The meter draws
the same solid rectangles directly without loading a GPU shader. Device
permissions, online services and physical hardware need separate testing.

## Language checks

The [corpus selection](tests/corpus.py) runs the original assertions in
61 programs from `semantics/corpus`. Both engines passed the same 217
tests with 585 assertions in 50 programs. The C23 runner passed another
21 tests with 83 assertions in 11 programs. The Rust CLI stops at a
refused event and its text queries omit SVG tspan content, so those
11 programs do not count as shared checks.

The shared programs cover action ordering, expressions, UTF-16 strings,
binary64 arithmetic and decimal formatting, list construction, records
and view updates. The selection leaves out other language features.
For example, trigonometric expressions and random draws still have
uncovered cases. Run both engines from the repository root with

~~~sh
make -C c23 test-corpus RUST_EXACT=/absolute/path/to/exact
~~~

## Build times and output sizes

The [build measurements](PERFORMANCE.md) compare the 14 Web apps below
in Rust and both C23 optimization modes. The [C23 package data](measurements/package.csv)
cover all 39 apps on Web, Linux and Android.

## Web pixel comparison

All 84 pairs matched byte for byte in Chromium 156 on Linux. The test
compares a fresh C23 screenshot with a fresh screenshot of the static
Web build from the Exact 3 Rust publisher. It covers 42 states at
390 × 810 in light mode and the same 42 at 1024 × 810 in dark mode.
Additional comparisons matched four pairs for Surface Meter, eight for
Apple Navigation, four for Apple Text, six for Apple Gestures and six
for Sentry. That brings the total to 112 pairs across 19 apps.
The other 20 apps lack a complete visual comparison. This covers neither native
platforms nor other browser configurations.

| Original app | Identical PNG pairs |
| --- | ---: |
| apple-tabs | 6/6 |
| apple-alerts | 6/6 |
| shop | 14/14 |
| apple-appearance | 4/4 |
| apple-list | 6/6 |
| apple-vectors | 4/4 |
| forma-starter | 4/4 |
| hello | 2/2 |
| notes | 8/8 |
| process-identity | 2/2 |
| stocktake | 6/6 |
| studio | 6/6 |
| tier2-text | 4/4 |
| web-fixture | 12/12 |

Install the [Web test dependencies](README.md#test-and-measure) and
[Stocktake dependencies](README.md#stocktake-dependencies). Set
EXACT_REFERENCE to the parent of the 14 published app directories.
Each directory has the name above and contains its own index.html,
routes and assets. For tier2-text the publisher needs an app.json with
a name and app identifier alongside the unmodified app.contract.

~~~sh
cd c23
EXACT_REFERENCE=/absolute/path/to/rust CHROMIUM_PATH=/usr/bin/chromium \
  bun web/test.mjs --parity
~~~

Apple Navigation uses the original Contract with `"web_viewport_fit":"cover"`
in a copy of app.json. The static Rust publisher requires constant
document metadata when the view can change fit. Apple Text uses the
official Rust `--embed` build because it needs a browser at render time.
Put the emitted index.js alongside this index.html in `apple-text/`.
The wrapper supplies the document base CSS from `web/src/output.rs`.

~~~html
<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<style>body{margin:0;font:1rem system-ui,sans-serif}</style>
<div id="host"></div>
<script type="module">
  import { mount } from "./index.js";
  mount(document.getElementById("host"));
</script>
~~~

~~~sh
EXACT_REFERENCE=/absolute/path/to/rust CHROMIUM_PATH=/usr/bin/chromium \
  bun web/test.mjs apple-navigation apple-text apple-gestures sentry
~~~

Apple Gestures needs the upstream Web motion module. The test swipes the
card open and closed, pans and pinches the photo, opens the drawer and
reorders rows in one list and across columns. The comparison uses wheel
input for the browser scroller. The standalone C23 test also exercises
drag handoff from the sheet to its contents.

Sentry uses an intercepted loopback receiver. The test records the UUID
inputs used for the SDK receipts and supplies those inputs to C23 so
the visible event IDs can be compared without editing the screenshots.
Both Web versions keep the receipt after a 503. The transport differs.
C23 sends display measurements in a transaction. The Rust Web example's
SDK sends spans and extra telemetry.

For Surface Meter, publish the original Rust example under
`$EXACT_REFERENCE/surface-meter`. Choose a Chromium build with WebGPU
and SwiftShader. On Linux with Xvfb, run this separately from the 84
standard comparisons because the Rust surface needs GPU compositing.

~~~sh
EXACT_REFERENCE=/absolute/path/to/rust CHROMIUM_PATH=/usr/bin/chromium \
  xvfb-run -a bun web/test.mjs surface-meter
~~~

The test checks painted pixels before capturing the initial state. It
changes the level, sends a two-finger pinch, verifies tap count and zoom,
then resizes the viewport for the second capture at each width.
The C23 surface draws directly to a canvas. The Rust reference uses a
WebGPU worker. The separate Surface Terminal reference failed to start
a Rust thread in this browser, so it has no matched pairs.

## Remaining Web references

The Rust Web publisher refused 16 examples in the configurations tested.
These failures concern the reference build. The C23 behavior checks run
for every app in the table.

| Examples | What stopped publication |
| --- | --- |
| apple-fields, apple-images | Dynamic text/search type, tint on an image without an eligible mask |
| frame, badge, live-video | No Web provider for the camera, cropper or video module |
| reading-room, form-check | The embedded browser provider has no Web target |
| koma, player | Display capture and playlist operations need runtime support |
| chat, files | Mutable Markdown content |
| fieldbook, sheet | The publisher could not specialize the draft or calculation functions |
| local-chat | Streaming NDJSON posts depend on a native provider |
| caltrain, duo-lab | Runtime station arguments and unsupported system bar controls |

Four more references published. The Surface Terminal startup failure is
described above. Navigation Forms did not open the discard dialog after
browser Back in the Rust run. Product Tabs has an animated native
progress indicator. SDUI Demo requires its companion server to attach
the demo client and serve data.

## Screenshot method

Each pair is saved in build/screens under its app and viewport. The
test checks the frame count and compares the entire PNG without masks
or tolerance. Both pages receive the same test data, including a shared
random identity that changes on reload. Shop reads the example catalog
from apps/shop/data. In apple-tabs the Rust overlay intercepts clicks,
so the test activates those controls through the DOM on the reference
page and uses the pointer on the C23 page.

Reference runs start Chromium with `--disable-partial-raster` for both
pages. Reusing previously painted tiles can round the edges of native
controls differently even between runs of the same build. Regular Web
tests and the shipped pages keep the browser defaults.

A separate check with partial rasterization enabled also matched all
84 fresh pairs. That check ran in batches and waited for Shop's search
reply and visible image requests to settle. The catalog includes image
URLs but no product photos, so the comparison covers the fallback.

Against the archived Rust screenshots with the original browser settings,
82 of 84 pairs matched. Two pixels on the rounded search field in Shop
differed by one color level at each width. The archived comparison also
covered the process identifier with a mask.
