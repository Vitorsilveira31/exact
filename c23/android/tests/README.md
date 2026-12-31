# Android widget tests

The host that this page describes is no longer in the tree. The C23 engine
is meant to run under the project's own Kotlin host, which stays unchanged.

Run in `c23/` on Linux or macOS with Make, a C23 compiler, Maven, unzip, JDK 21
and Android SDK platform 35 (`JAVA_HOME` and `ANDROID_HOME` set).
Set `SDK_PLATFORM=android-36` to compile the widget suite against SDK 36.
Robolectric still runs the widgets at API 35.
The APK build has no Maven or Robolectric dependency.
Use Maven once to populate the test classpath, including Android 15.
AndroidX supplies its classes inside AAR archives.

```sh
deps=$PWD/build/widget-deps
mvn -B -f android/tests/pom.xml org.apache.maven.plugins:maven-dependency-plugin:3.8.1:copy-dependencies \
  -DoutputDirectory="$deps"
for lib in "$deps"/*.aar; do
    unzip -p "$lib" classes.jar > "${lib%.aar}.jar"
done
```

On Linux with SDK 35, `make test-jni-text` builds a JNI
library for the original route location values contract and runs it under
Robolectric. The test checks embedded zero bytes and long UTF-8 values
at the Java boundary. Override `WIDGET_DEPS` for a shared dependency cache.

Compile the Activity and JNI declarations once. Each Contract has its own
shared library and JVM so no state or native bindings carry between cases.

To run just a few apps, use `make build/contract` and
`bash android/tests/widgets.sh caltrain files shop tier2-text`.
Run `python3 tests/android_manifest.py` to check the APK manifest rule
independently. It uses temporary feature headers and needs no SDK.

The tests exercise light and dark vector pixels, tab navigation and history,
alert cancellation and resizing, per-field keyboard hints, hover events,
line clamping, text spans and reflow. Tier2 Text checks the initial 280 pt
column and the 190, 270 and 330 pt actions. It checks greedy and balanced
breaks, the updated subtitle bitmap, fit-content labels and the drawable
callback that releases the button ripple. The same command runs
[`selection.contract`](selection.contract) to check explicit, inherited
and disabled text selection on labels and styled spans. The separate
[emulator comparison](../compare/README.md#tier2-text-on-an-android-emulator)
checks the rendered pixels against the Android Rust host. Forma Starter uses
Robolectric native graphics for the same font metrics as the screenshot
test. It checks the default 34 dp button height, 16 sp add symbol and
all four counter increments. Apple Tabs and
Apple Images use test connections installed before Activity startup.
The image case delays one reply to verify cancellation, shares downloads
across rows and tests native decoding, tint, scaling and removal. An HTTP
503 from the failing image delivers `error` to the Contract, matching the
Rust image event. The [pixel comparison](../compare/README.md) checks
four stages of this same interaction with both Android hosts.
Process Identity checks two refreshes without opening a connection.
Surface Meter checks pixels, taps, two-finger zoom and the unscaled level.
Apple List holds the first page pending during search, tests the 300 ms
delay and cancellation, then scrolls two synthetic pages of 30 rows each.
Apple Navigation checks internal links, system Back, the size and position
of the heading and status icon, scrolling, safe area changes and both adjustable sheets.
Apple Appearance checks the opacity of a whole group, event propagation,
tap targets, hover labels and the dimensions of the inset list.
Product Tabs checks selected tabs, radio and toggle state, the busy panel
and the inline alert. It reads the accessible progress range at 40% and
80% and checks that the indeterminate ring has no numeric range. A DOM
`id` can identify a panel without creating an extra `testId`.
Studio injects a local socket substitute before startup. It checks board
refreshes, delayed polling, HTTP 409, card selection and the JSON edit body.
Apple Gestures dispatches synthetic touch and multitouch events, including
the photo pan origin, hold cancellation, the inner scroll handoff and a drag
to an empty list.
Stocktake uses the pinned ZXing JAR described in the [Android setup](../README.md).
It reads and writes a temporary inventory and decodes a synthetic QR image.
Camera permission, preview and clipboard are simulated. Set `ZXING` to the
verified JAR path for this case.
Badge checks the illustration's colors and the crop dialog, including pan,
zoom, rotation, cancellation and reset.
Frame checks the sample landscape, grid, countdown, retake and color
sampling. Injected camera, settings and clipboard handlers exercise
their callbacks without touching hardware or system data.
Navigation Forms uses a simulated socket for the item list, individual
records and PATCH requests, including HTTP 409, retry, refresh, field
validation, discarded drafts and switching between tabs. The two tabs
must have equal widths and fill their navigation bar.
Koma replaces PixelCopy with an in-memory callback. The shortcut case
succeeds and the button case receives a simulated failure.
Sentry uses a socket substitute for the transaction, coupon error, feedback
and anonymous message. It validates independent event IDs, feedback linkage,
body lengths in UTF-8, a refusal and retry, and redirect rejection.
Form Check and Reading Room exercise the embedded documents, pane sizing,
tab and dialog behavior and the WebView command bridge. Robolectric's
WebView shadow simulates navigation, DOM replies and message callbacks.
It does not render a live Chromium page or execute the page's JavaScript.
Live Video decodes a synthetic JPEG from a simulated chunked MJPEG stream,
checks aspect fit, pause, resume, local pointer events and relay refusal.
No socket connects to a real receiver.

The editor tests also load `c23/tests/input-hints.contract` and the original
`host/windows/tests/password.contract`. They check Android password masking,
keyboard flags and selection when the same field switches between a password
and a visible phone number.

The Make target runs the persistence, input, logical spacing, action,
worker, surface and Web fixtures followed by all 39 original apps. Koma runs twice to
cover both entry points. Set `APPS` to select specific examples. The
fixtures still run, including all five [logical spacing cases](../../README.md#logical-spacing).
The action tests mount four original Contracts.
`let` reads the measured height of the parent and exercises child state.
`insets` checks the editing label while focus moves from the field to the
dismiss button. This test does not simulate a software keyboard.
`accessibility` checks the compose outline before and after naming
and pressing the button. `tabs` checks the home and heart outlines,
switches tabs and checks the selection on both buttons. The same suite
compares smooth cubic and quadratic SVG curves with their expanded
control points. These are Android widget checks outside the Rust
screenshot totals.

`make test-android-images` runs the [C model](../../tests/android-images.c)
without Robolectric. Its [symbol test](../../tests/android_symbols.py)
compares the generated image assets with the original
[kernel table](../../../kernel/tables/schema.json). The 456 spellings
cover 99 roles, 67 aliases, Apple names and normalized separators.
The 15 Material overrides take precedence over the default paths.
An unknown Apple name has no asset. A second test switches a state
value from a filled star to a URL and then to an outlined heart.
Each change replaces both the image source and the attached path.

WorkerFixture supplies data to ten unchanged
Contracts through an Android Application. It checks arguments and replies
with nested data, quotes, accents and supplementary Unicode characters.
SurfaceFixture exercises five original canvas
Contracts using a native view supplied by the Application. The tests cover
the view lifecycle, rendering below Contract children, messages and updates
to multiple readers of the same surface.

```sh
make test-android
make test-android APPS="hello apple-tabs apple-alerts"
```

Pass `WIDGET_DEPS=/absolute/path` to use a different offline classpath
or `HOSTCC=clang` to select the C23 compiler. The [test script](widgets.sh)
rebuilds the shared library for each example and returns a failing status
if any run fails.

The separate persist case preloads SharedPreferences and opens the
Activity. It checks that an invalid field keeps its default, a refused
action leaves storage intact and an accepted edit updates the JSON values.

Run `bash android/tests/widgets.sh web-fixture/events` from `c23/` to
exercise the original events fixture. It uses a mock response for the
rows request and checks focus changes, typing, commit on blur and both
scroll axes. Android text fields leave the Contract's `keydown`, `keyup`
and `keycapture` values empty, as the Rust compiler warns.

Run `bash android/tests/widgets.sh web-fixture/expr` to compare the
mounted text with the upstream Chromium recording. Run
`bash android/tests/widgets.sh web-fixture/nodes web-fixture/wprops`
to check image addresses, dimensions and accessibility descriptions
before and after state changes and mocked product responses. These
root-relative URLs have no site origin on Android.

Run `bash android/tests/widgets.sh editor editor-multiline` to replay the
first editor Contract from the [Linux test suite](../../../host/linux/tests/desktop/editor.rs)
and a multiline variant. The tests check focus commands, live edits,
reverting to the original text, confirmation before blur, repeated
keyboard actions and newline insertion in a textarea without submit.

The Surface Terminal and Web Fixture checks draw the sample log and
the two bundled SVGs with Android's native graphics library. The suite
also checks four-pane capacity, zoom, scroll, the measurement grid,
query and fragment navigation, local validation and all five feed updates.
Notes reads its test responses from `apps/notes/data`. Its mock connections
cover retries, drafts, edited and empty PATCH bodies, failed saves, the
list refresh and cancellation on Back without resolving the example host.
Local Chat uses an in-memory socket for model discovery, failure and
retry, a single answer, a chunked reply split within a UTF-8 character
and stopping a pending stream. Clipboard and document-picker interactions
stay in Robolectric.
Chat history reads a generated 40-message conversation and writes
the starred note through in-memory content streams. It checks cancellation,
retry, keyboard navigation, search, a matched line outside the viewport,
switching views and a small embedded PNG.
Player uses a simulated picker, three synthetic track descriptors and
mock MediaPlayer callbacks. It checks transport controls, keyboard seeks,
bookmarks, track order, video sizing and an in-memory M3U8 export. Actual
device codecs and audio output remain untested.
SDUI Demo exercises the feed sections, scratchpad, fallback, three mortgage
sliders, chart scrubbing, quiz, diagram and closed artifact preview.
The test draws the chart and pipeline into Android bitmaps.
Fieldbook uses Robolectric's temporary app directory for note creation,
draft recovery, saves and deletion. The suite also exercises notes in
the virtual list, Markdown preview, the focus timer and narrow windows.
Files receives synthetic cursors, UTF-8 text and a generated PNG from an
in-memory document provider. The test covers cancellation, retry, folders,
multi-selection, clipboard, relative paths, UTF-8 decoding, search excerpts,
keyboard navigation, the local preview link, Markdown, images and pagination.
The real Android storage picker and provider permissions need a device.
Sheet needs Bun for its local test data. The suite compiles and runs the
original TypeScript using Stock.tsv and a synthetic two-row table, then
replays the table's replies in place of Robolectric's inactive WebView.
The test covers Shift selection, sorting, formula editing, keyboard
submission, undo, redo, copying, TSV export and discard confirmation.
The Android System WebView integration still needs a device.

Shop exercises the local catalog and search lists, paging, sort, navigation,
first-row text colors, row spacing, field alignment, the original JKT-12
example, photo geometry, gallery indicators on scroll
and resize, variant selection and cart quantities. It also opens
[`item-entry`](item-entry/app.contract) without the catalog and checks
the native field and its submission. It checks that checkout cannot open
an external activity and that the HTTP request queue stays empty.
The [item entry comparison](../compare/Shop.md) also checks the original
Kotlin component's pixels and submission behavior.

Caltrain checks the seeded Mountain View board, map geometry and train pixels,
the clock, artwork selection, CRT scanline spacing, light motion, card depth
and opacity after 100 ms, station search, hover and focus,
the Palo Alto route and the Android deck card. A simulated permission grant
exercises starting, delaying and ending a departure notification.

Duo Lab exercises continuous and simulated split viewports, item selection,
independent pane controls, scroll positions, reflow, note editing, sheet
resize, keyboard focus, measured positions, navigation and dialog actions.
The guide tests switch list modes, round-trip a query through navigation
and check the local WebView's access restrictions. They do not execute its
inset script or use a physical hinge.
Physical folding and on-screen keyboard behavior still need device coverage.

Robolectric exercises the actual Activity, Android widgets and compiled C23
runtime through JNI. These checks cover behavior and selected layout and
pixel properties. Device rendering, the software keyboard and visual
parity still need verification on Android hardware.
