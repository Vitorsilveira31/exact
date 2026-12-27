# Exact in C23 · experiment

The experimental compiler reads the original Contract source and generates
C for the selected screen and its actions. **31 of 60 application entry
points** currently build an initial tree. See the [app inventory](COVERAGE.md)
for the first failure in each remaining app. All examples use their original
source files.

* [Hello](../apps/hello/app.contract) displays “Hello world”.
* [Select Walk](../apps/select-walk-fixture/app.contract) exercises nested
  components, padding, props and forwarded slots.
* [Variable Type](../apps/variable-type/app.contract) uses the original
  Roboto Flex subset. The C runtime projects viewport changes, pointer
  capture coordinates and keyboard steps onto the pad and the poster.
  Font rasterization and the available axes depend on the host.
* [Video Player](../apps/video-player/app.contract) embeds the silent
  H.264 clip from the app. The C view receives playback callbacks,
  controls the delayed seeks and switches sources. Only the original
  local clip and simulated network errors are used in the tests.
* [Carousel](../apps/carousel/app.contract) binds one row template at
  a time to the C port of the original card and post data. Hosts copy
  each visible row and can drop offscreen ones. The 2,000-card eager
  strip and the virtualized 25,000-card strip use the same dimensions.
  The C projection measures one full cycle of repeated widths or post
  types and reuses those offsets when a scroll jumps ahead.
* [Stream Fixture](../apps/stream-fixture/app.contract) requests only
  the app's loopback server on port 4340 after a mode is selected. The
  C port of the mapper handles partial envelopes and fragmented WebSocket
  messages. Standalone execution parses frames. The dedicated agent's
  decoder instrumentation and throughput gate are separate. Running the
  [original server](../apps/stream-fixture/serve.mjs) on first use needs
  macOS to produce the recordings. Tests supply local data.
* [Textflow](../apps/textflow/app.contract) replays the original six
  colliding discs and fourteen-part dancer from [C geometry](geometry.h).
  A shared interval calculator excludes shapes from prose lines. Each
  host measures words and fits them in those intervals. Line breaks and
  baselines can differ. The layout handles this app's shapes and prose,
  with no general bidi or hyphenation implementation in C.
* [Geofence Fixture](../apps/geofence-fixture/app.contract) uses simulated
  crossings in tests. Android registers proximity alerts with LocationManager
  and saves regions in private preferences. Background access needs a
  separate grant in Settings. Reboot registration is not implemented.
  Web and Linux show the original unavailable state.
* [Activity Fixture](../apps/activity-fixture/app.contract) imports its
  local definitions and handles both routes. Android shows ongoing
  notifications for departures, refuses unsupported alerts and does not
  request promotion on SDK 35. Web and Linux report unlinked activities.
  This does not implement WidgetKit or the iOS extension.
* [Completion Storm](../apps/completion-storm/app.contract) drives the
  original loopback fixture with up to 128 concurrent requests. Run
  `bun apps/completion-storm/fixture.mjs --api-only` on the same loopback network.
  Android devices need forwarding for ports 4319 and 4320. The C port
  retains the original labels, including references to the Rust parser.
* [Contacts and Calendar](../apps/contacts-calendar-fixture/app.contract)
  sends five startup reads and four button actions through typed calls.
  Android reads contacts and calendars with permission. Save can write
  an event on a device. The browser uses the official package adapters,
  including the contact picker where available and iCalendar download.
  Linux shows the substitute statuses and unavailable actions.
* [Map Demo](../apps/map-demo/app.contract) reads tile settings from
  `app.json`. The browser embeds the app’s original map component. Linux
  and Android use those same OpenStreetMap tiles. Android therefore has
  a different base map from builds using the Google Maps SDK. Normal use
  downloads tiles from the configured service. Tests supply local tiles.
* [Unsaid](../apps/unsaid/app.contract) runs the original six routes,
  including a virtualized 240-row list with nested scroll areas. Its
  actions emit clipboard, haptic, share and URL requests to the host.
  The input rewrite supports ASCII and Latin-1 case conversion. Linux
  offers copy and email options for sharing and has no haptic output.
* [Messages Stress](../apps/messages-stress/app.contract) recreates the
  original synthetic provider, including its six body templates and UTF-8
  counters. C binds rows by ID. The web host measures wrapped text. GTK
  and Android retain the eager records but recycle visible widgets for
  large inputs (over 1,000 rows on Android). The displayed Rust references
  belong to the original copy. The composer keeps one local echo.
* [Large Live List](../apps/large-live-list/app.contract) pages by anchor,
  replays offline sends and handles duplicate frames, acknowledgement
  loss and sequence gaps. Build with `MESSAGE_SOCKET=ws://127.0.0.1:48732`
  for the original loopback server. The default fixture is offline.
  The C store represents seed rows by their numbers and saves a compact
  snapshot to IndexedDB or a native private file. Its format is separate
  from the original SQLite database. It holds up to 1,536 additional
  messages across the three threads, with 100 queued per thread.
  Each mode has its own store. The headless runner uses memory only.
* [Type Tour](../apps/typetour/app.contract) loads the original seven faces
  of Exposure Sans and Exciting Lilt. The lock screen links directly to a
  thread. Settings include appearance, text scale, switches and date/time
  fields. The six message threads are local examples.
* [Shared Elements](../apps/shared-elements/app.contract) covers photo
  grids, a 200-row list, cards, tasks, navigation and two independent
  video portals. Moving a portal preserves its player and local count.
  Linux applies the destination immediately per the original example.
  Android exercises player lifecycle with a test double.
* [Canvas Gallery](../apps/canvas-gallery/app.contract) draws the original
  fixtures with the app’s TypeScript and browser canvas on Web, Cairo on
  Linux and Android Canvas. The two capture actions share the C dispatch
  and permission checks. A preview holds an encoded image in memory inside
  the app. Text, effects and
  antialiasing depend on the renderer.
* [Reflow](../apps/reflow/app.contract) uses the original prose, artwork
  coordinates and three Exposure Sans faces. The C providers compute ball
  positions, the dragon silhouette, 36 cards and the scroll positions of
  a 1,200-card wall. The wall publishes up to 80 cards around the viewport.
  The line walker covers the alphabet and break opportunities in this
  fixture. The checked-in advance tables and prose can be rebuilt from
  the source files with Python and fontTools using reflow-data.py.
* [Update Lab](../apps/update-lab/app.contract) runs both probes in C.
  Their original labels and edit instructions stay intact. The compiler
  reads the version and multiplier literals from the original source
  files as data. Rebuild after editing them. Live replacement of running
  code and the dev server's update badges are outside this path.
* [SVG Gallery](../apps/svg-gallery/app.contract) compiles all ten stages
  and routes presses to the shapes and groups on stage six. The browser
  handles SVG paint and hit testing. Native effects and text metrics can
  differ. On Linux the GTK SVG image loader can use the system librsvg
  plugin, which contains Rust code. The build does not compile Rust.
* [Motion Gallery](../apps/motion-gallery/app.contract) uses the six
  original GIF and WebP files across seven image elements. The compiler
  embeds each file once. The two pages share the same state machine and
  the host starts the sharpening timer after the first paint.
* [Sparkline](../apps/sparkline/app.contract) renders the 40 deterministic
  series computed by the [C data port](coins.h). Freeze pauses the ring
  and finishes the line. Tick advances every third series. The compiler
  shares one rendering loop across these read-only rows. The C model
  retains all 40 rows even when only part of the list is visible.
* [Module Fixture](../apps/module-fixture/app.contract) calls a C port of
  the original location source. Only the Locate action requests a position.
  Linux uses the package substitute. Automated tests use synthetic inputs.
* [Listen Fixture](../apps/listen-fixture/app.contract) maps local socket
  events in C, displays the latest 20 messages and keeps pending replies
  in order. Starting this example on Linux opens its declared Unix socket.
  The browser and Android show the unsupported state from the original app.
* [Orientation Fixture](../apps/orientation-fixture/app.contract) resolves
  the orientation requests from the page, nested sheets and independent
  controls. The dialog only requests a wake lock while open. The actual
  lock depends on platform support and user agent policy.
* [Theme Fixture](../apps/theme-fixture/app.contract) reads the original
  design, changes the app mode and swaps the two dark preview pins.
* [Forma Host](../apps/forma-host/app.contract) supplies theme values to
  the Android swatch. The Apple module is unavailable on these three
  platforms. Its two slots stay empty and the counters stay at zero.
* [Weather Now](../apps/weather-now/app.contract) searches cities and loads
  forecasts from the two HTTPS sources declared in the app. The Web, GTK
  and Android hosts send the requests. The automated tests supply local
  responses, including errors, retries and out-of-order completions.
* [Windows Desk](../apps/windows-desk/app.contract) edits the title and body
  and switches between samples. **Save As only clears the dirty indicator.
  It writes no file.** File dialogs, changing the editor font and pinning
  an OS window belong to the original Windows presenter.
* [Material Specimens](../apps/material-specimens/app.contract) displays
  its launch instructions. Select one of the 24 supported controls at
  compile time. The C23 path cannot load plans through `x_plan`.

The compiler and runtime build without Cargo, Rust, a game engine or a
JavaScript engine on native devices. The rest of this checkout remains
available for reference. The commands below use only the experimental
path. The root Exact CLI still runs the original toolchain.

## Run an existing app

Use GNU Make 4.3 or later and a C23 compiler such as GCC 14 or Clang 19. Run these
commands at the root of the checkout. `APP` is relative to `c23/` or an
absolute path. Each build selects one Contract. Finish a build before
starting another for a different app in the same checkout.

```sh
make -C c23
c23/build/exact

make -C c23 headless APP=../apps/windows-desk/app.contract
c23/build/exact tap checklist type title Edited tap pin

make -C c23 linux APP=../apps/windows-desk/app.contract
c23/build/exact-linux

make -C c23 android APP=../apps/material-specimens/specimens/filled-button.contract
make -C c23 web-file APP=../apps/windows-desk/app.contract
make -C c23 web APP=../apps/select-walk-fixture/app.contract
python3 -m http.server 3000 --directory c23/build/web
```

The first command prints the tree for [Hello](../apps/hello/app.contract).
For the web build, use Clang with `wasm-ld` and Bun as pinned in the root
package.json. Open `c23/build/exact.html` directly for the standalone
Windows Desk file, or visit [localhost:3000](http://localhost:3000) after
starting the server for the three-file Select Walk build.
Bun assembles the original web shell, neutral look and palette. The
browser runs the compiled state machine in WebAssembly. The DOM adapter
uses the appearance markers in [element.rs](../host/web/src/element.rs).

| Target | Requirements and limitations |
| --- | --- |
| [Linux](desktop/README.md#linux) | GTK 3, pkg-config, libcurl for HTTPS sources or local streams (WebSocket support for streams) and libwebpdemux for animated images, Fontconfig for fonts and FFmpeg for video. GTK draws the widgets using a subset of Exact's neutral metrics. |
| [Android](android/README.md) | Android SDK and NDK, JDK, zip. Java views call C through JNI. The APK uses a local debug key. Network and stream sources enable the Internet permission. |
| [Web](web/host.js) | The DOM and the original stylesheet. This path has its own event adapter. |
| [iOS and macOS](apple/README.md) | Xcode, UIKit and AppKit. Pending testing with Apple SDKs. |
| [Windows](desktop/README.md#windows-x64) | MinGW-w64 and Win32. Pending testing on Windows. |

These adapters do not yet reproduce every detail of Exact's renderer.
In particular, GTK replaces the Linux painter and Android uses native
widgets with selected Material drawing rules. Assess screenshots separately
from state and event tests. No binary includes the Rust implementation as
a fallback.

## Coverage

* A root component, named sibling imports and local components with scalar state and actions with props and slots,
  typed scalar state, small string lists, pure functions,
  derived values, actions with parameters, local bindings, conditionals,
  templates and a subset of string operations. Numbers support fractions in the signed 32-bit
  range and formatting up to nine decimal places. Arithmetic supports
  addition, subtraction, multiplication, division, remainder, rounding, min and max.
* HTTPS GET sources with fixed hosts, encoded parameters, record
  projections, optional values, bounded lists and explicit refresh.
  Responses are limited to 65,535 bytes per request. A result from a
  superseded request cannot overwrite the active selection.
* The sibling `app.forma` file supplies light and dark tokens, mode
  overrides, component parameters and role names. The renderer resolves
  pins per subtree. A subset of border, shadow, gradient, SVG circle and
  transition properties is available, with host-specific drawing.
* One root, rows, columns, text, headings, buttons with text or the add
  symbol, text inputs, checkboxes, radio controls, lists, selectors and
  multiline fields. These controls have been exercised on the web, Linux
  and Android. The Apple and Win32 hosts cover a smaller subset. Layout
  includes padding, gap, flex, start alignment and selected dimensions.
  `for item, i in items key=i` reserves
  a fixed number of views. Hosts refresh existing widgets on each event.
* One model per process. All assignments read the pre-event state and
  commit together. Invalid arithmetic and capacity overflow cancel the
  event. Strings hold at most 1,023 UTF-8 bytes. General string lists hold up to 16 items
  of 255 bytes each. The tree has at most 1,024 nodes, including hidden rows.
  Read-only templates for the Carousel data sources use separate
  bindings. Their logical item counts can exceed the node limit.
  State precedes derives, then actions and the view.
* The generated header in `c23/build/app.h` contains only the selected
  program. It is private to this build. The C path does not consume Rust
  plans, `app.json`, general package resolution and modules, persistence,
  general networking, TypeScript logic, full CSS, arbitrary SVG or motion. Larger
  examples including Calendar and Shelf cannot run yet. The Material
  launcher displays its original prompt. Build an individual specimen
  directly to exercise a control.

## Tests

```sh
make -C c23 test
bun install --frozen-lockfile
cd c23
CHROMIUM_PATH=/path/to/chromium bun web/test.mjs
```

The first command compiles the inline tests of selected
[semantics fixtures](../semantics/corpus) and two boundary tests. It also runs
the original Weather Now app against deterministic JSON responses and checks
theme changes in both Forma examples. The orientation checks follow the
interactions from the original app's drive script. The provider tests
exercise permission changes, stale positions, echo, delayed replies,
disconnects and the message history limit without opening a socket. The chart test checks the 48
points in each row and which series move on Tick. The motion test
checks the embedded files against the originals, one-shot timer behavior,
class overrides and the 36 animated bars on the second page. SVG tests
check the stage controls, style attributes and per-component state.
Update Lab checks both probes, pause, note input, stepping and reset.
Variable Type checks the font, pointer cancellation, keyboard steps,
poster press, resize and reduced motion.
Video Player checks source changes, delayed seek coalescing, playback
events, progress, focus and fullscreen requests.
Carousel visits all 25,000 cards, checks cumulative pixel offsets and
rebinds a nested inbox and strip in both feed modes.
Stream Fixture covers split AVCC, SEMU with 64-bit timestamps, three
simultaneous feeds, errors, cancellation and stale deliveries.
Textflow covers the seven scenes, drag bounds, periodic motion, pause
and the line widths available next to circles, polygons and quotes.
Geofence Fixture tests cover permission denial, enter and exit, arrival
notifications and the twenty-region limit with synthetic coordinates.
Activity Fixture covers both URLs, tool dispatch, notification updates,
restoration, removal and unavailable activity kinds.
Completion Storm checks ticket invalidation, independent control requests,
128 results, cancellation and HTTP, JSON and payload failures. Test traffic
uses loopback fixtures or simulated transports.
Contacts and Calendar checks the September and October UTC bounds,
contact names, a page of 150 events, revoked or missing access, stale
responses, save and editor results. Tests use synthetic records only.
Map Demo covers the four pins, nested price badges, marker and button
selection, zoom limits and movement callbacks using synthetic map tiles.
Unsaid covers all six routes, dialog confirmation and cancellation, menus,
context actions, input rewriting, submit and row jumps. The test replaces
external actions with local checks.
Messages Stress checks the UTF-8 fields of 110,701 rows across six cases
against values computed from the original model, 120 ticks, navigation
between bounded windows, reply and the composer. Web static captures use
the original renderer with motion disabled. Swipe and timers have separate
interaction checks.
Large Live List exercises both modes, window anchors, malformed snapshots,
relaunch, queue overflow, burst delivery, deduplication and acknowledgements.
Socket tests use loopback or an in-memory transport.
Type Tour exercises both settings screens, notification routing, the six
conversations, submit and send. Web comparison includes 24 captures in
two viewport and theme combinations.
Shared Elements checks all eight tabs, list jumps, both directions of
navigation and the lifetime of the two media portals. Web comparisons
include 32 captures after the transitions settle.
Canvas Gallery checks all six pages, stateful drawing, scale, resizing,
the blank canvas, both formats and refused captures. Chromium uses the
upstream Canvas comparison tolerances in drawing regions.
Reflow checks animation, pause, drag, wall scrolling, shuffling and
columns. A separate check compared all fields of 252 provider responses
against the original Rust data functions at 12 widths and three states.
Font rasterization and host line breaks still vary.
The browser suite builds each original source and saves screenshots for
390 px light and 1024 px dark viewports under `build/screens/`. Pass
sample names to limit the run, e.g. `bun web/test.mjs hello windows-desk`.
The [GTK tests](desktop/README.md#run-the-original-fixtures-under-xvfb)
and [Android widget tests](android/tests/README.md) use the same sources.

### Optional comparison with the original web host

Use the original toolchain for this comparison only. Install its pinned
Rust version and dependencies or use its prebuilt tools. From `c23/`, run

```sh
export CHROMIUM_PATH=/path/to/chromium
export EXACT_REFERENCE="$PWD/build/reference"
EXACT_BUILD_REFERENCE=1 bun web/test.mjs hello windows-desk
bun web/test.mjs hello windows-desk
```

The first run stages a copy of each Contract beside a minimal manifest
and calls the original `host/web-js/build.mjs --render none --production`.
Set `EXACT_REFERENCE_ROOT` to use a separate checkout for that step.
The second run reads the existing references. Specify the desired sample
names. Some cases need special handling. Module Fixture has no standalone
Rust data binding on Web, so only its C interaction test runs. For Sparkline,
provide a prebuilt reference under `$EXACT_REFERENCE/sparkline` with the
original coin data for versions 0 and 1. The comparison here used values
from the original `coin` function via a temporary data provider.
Update Lab uses the original TypeScript and precomputed outputs from its
Rust probe for the reference. Variable Type has interaction tests only.
The original motion build requires a specific nightly Rust toolchain.
Textflow also uses interaction checks. The C port was compared with
the original geometry functions at nine times and two widths. Among 360
records, outlines and clip paths matched exactly and the largest position
difference was below 0.000000001 px. This comparison excludes font layout.
Carousel compares against the original card and post data in a local
reference provider. Forma Host uses the original development build because its Apple swatch
has no Web implementation. Each test runs the same interactions
and compares PNG bytes from Chromium where available. Motion Gallery masks
the changing GIF and WebP frames. Video Player compares a decoded frame
separately and masks the playback rectangle for control transitions. This comparison isolates the
Contract view. App manifests, data providers and OS integrations need
separate tests.

## Measure a build

Use a separate checkout or move the existing `c23/build` out of the way
for a clean measurement. This also moves the local Android signing key.
Report the toolchain, Contract, clean build time, repeat time, output size
and total build directory size together.

```sh
time make -C c23 web APP=../apps/hello/app.contract
time make -C c23 web APP=../apps/hello/app.contract
wc -c c23/build/web/*
du -sh c23/build
```

A web payload includes the HTML, CSS, adapter and Wasm together. A Linux
executable uses shared GTK libraries. An Android package includes the
selected ABI. Toolchains, dependency caches and checkout size are separate
costs. Compare identical features and build profiles before inferring a
speed or size improvement.

## Navigation

The C23 router holds one stack of up to 16 visits per tab, for up to 16
tabs. The host projects the current page, and actions implement push,
replace, open, go, back and select. Parameter matching and fragment
handling cover the original tabs, verbs and fragment fixtures. URL
canonicalization, redirects, history restoration and transitions still
need more work.

```sh
make -C c23 specimens
make -C c23 headless APP=../apps/material-specimens/specimens/top-app-bar-up.contract
c23/build/exact tap push
c23/build/exact tap push back
make -C c23 web APP=../apps/material-specimens/specimens/navigation-bar.contract
```

All 24 Material sources launch separately. The new bar tests passed on
GTK and Android 15 Robolectric, and 14 Chromium frames matched the
original across both viewport sizes. The 15 inline routing tests bring
the headless suite to 72 cases. The [inventory](COVERAGE.md) tracks app
entry points separately.

## Results for 16201887

The reference checkout was `87bcb62a`. The original app and semantics
sources were unchanged. The [inventory](COVERAGE.md) counts applications
separately from controls and language tests.

| Check | Result |
| --- | --- |
| Headless language tests | 55 inline cases from 23 original files and 2 local boundary tests passed |
| Chromium 156 | 29 original sources, 66 matching PNG pairs at 390 × 720 light and 1024 × 720 dark |
| GTK 3.24.49 on Xvfb | 29 original sources passed the widget tests |
| Android 15 on Robolectric with JNI | 29 original sources passed in groups. ARM64 APK signing and alignment checked separately |
| Application and Material inventories | 4/60 and 21/24 launched. Both commands still return failure |

The 29 sources are four application entries, 21 Material specimens and
four semantics fixtures (actions, committed input, branches and dynamic
test IDs). The browser captured additional frames for button actions,
conditional views and Windows Desk edits. Chromium used the same font
environment and full rasterization on both paths. The single-file HTML
versions of the four apps and 21 controls also matched their initial
1024 px dark references when loaded into a browser page without network
access. The managed browser blocked direct navigation to local file URLs.

The native tests cover interactions and selected layout properties. In
Select Walk at 480 × 560 the GTK body started at (10, 246) with width
460, matching the Rust kernel's monospace test setup. The GTK root was
364 px high and the kernel's was 348.8 px high. The test kernel measures
lines at 19.2 px and GTK measured 23 px. A full Linux painter comparison
and Android device screenshots remain open.

### C23 build measurements

One run on a shared Linux x86-64 machine with four virtual CPUs. Each
target began with an empty build directory and installed tools. The
first run includes compiling the C23 compiler and, for Android, generating
the debug key. Repeat used the same files. Switch changed `APP` from
Hello to Select Walk and reused the build directory. Times are wall
seconds. Sizes are sums of file lengths in bytes, before compression
for transport.

| Target | Clean Hello | Repeat | Switch | Hello output | All Hello build files | Select Walk output |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Web | 1.968 s | 0.015 s | 0.361 s | 29,760 | 64,091 | 31,819 |
| Linux | 2.354 s | 0.020 s | 1.113 s | 26,592 | 60,923 | 27,344 |
| Android arm64-v8a | 10.134 s | 0.017 s | 1.009 s | 53,770 | 252,780 | 53,770 |

GCC 14.2 with `CFLAGS="-std=c23 -Os -s"`, Clang 19.0.1 with `-Oz` for
Wasm and Android, Bun 1.4.2, Android SDK 35, NDK r28c, JDK 21 with
`JAVA_TOOL_OPTIONS="-XX:ActiveProcessorCount=2 -XX:TieredStopAtLevel=1"`.
The web size counts index.html, host.js and app.wasm. The optional Hello
single-file HTML is 32,575 bytes. GTK dependencies, SDKs and source
checkout size are excluded. Keeping both implementations in this branch
still incurs the storage cost of the original sources.

### Web builds with tools already installed

These medians cover three fresh output directories per path and app.
The build order alternated. The commands were `make -C c23 web APP=…`
after `make -C c23 build/contract`, and the original
`bun host/web-js/build.mjs <input> --out <output> --render none --production`
with the minimal manifest described above. The original compiler and
filesystem helper were already built with Rust 1.100.1 in the debug
profile. Production here applies to the JavaScript bundle.

| Original Contract | C23 median | Original median | C23 web files | Original HTML + main JS |
| --- | ---: | ---: | ---: | ---: |
| Hello | 0.436 s | 7.499 s | 29,760 B | 146,330 B |
| Windows Desk | 0.389 s | 5.587 s | 69,006 B | 202,588 B |

The original size excludes the manifest, duplicate shell, plans and
optional JavaScript chunks. The two build pipelines perform different
work. In particular the C23 path skips much of the original framework
and packaging, and the compiler optimization settings differ. This
experiment cannot isolate a language effect or predict results for the
remaining apps.
