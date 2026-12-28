# Run Exact 3 examples with C23

The experiment compiles one original [app.contract](../apps) into a C header
and links the UI, state and actions with a native host or WebAssembly.
Use the Make targets below. The upstream Exact CLI still builds Rust.
These targets run without Cargo or rustc. All 39 top-level examples
outside the three game HUDs launch. See the [coverage list](COVERAGE.md)
for the behavior exercised in each one. The platform adapters cover
these examples and only a subset of the full Exact APIs. The compiler
does not automatically translate an app's custom TypeScript or Rust
providers into C.

## Compatibility with Rust

For 39 top-level apps and 63 [nested entry points](COVERAGE.md#nested-web-entry-points),
the compilers made the same **306 host decisions**. Both accepted 243
combinations of source and platform and rejected 63. Use
`make -C c23 check HOST=linux APP=../apps/notes/app.contract` to check
an app against the target rules. The experimental build also runs
some examples that the upstream host rejects.

The compilers also agreed on all 195 checks of the
[65 standalone Contracts](#standalone-contracts) across the three hosts.
The [nine additional compiler fixtures](HOST_CHECKS.md#additional-contract-fixtures)
matched in 27 cases. In a [separate test of 578 invalid programs](HOST_CHECKS.md#invalid-contracts),
both compilers rejected all 578 on each host. That brings the total to
**2,262 matching decisions** across Web, Linux and Android. Both compilers
accepted 373 cases and refused 1,889. Most of the refusals are intentionally
invalid inputs. These counts cover acceptance for the tested sources.
Diagnostic wording, UI and provider behavior need separate tests. For Android apps with
custom operations or drawing, see
[app-provided Android code](android/README.md#app-provided-android-code).

| Pixel comparison | Original apps | Matching states |
| --- | ---: | ---: |
| [Web in Chromium](COVERAGE.md#web-pixel-comparison) | 22 | 138/138 |
| [Linux opening and resize](COVERAGE.md#linux) | 24 | 192/192 |
| [Linux Fieldbook workspace](desktop/README.md#fieldbook) | 1 | 16/16 |
| [Linux Surface Terminal](desktop/README.md#surface-terminal) | 1 | 20/20 |
| [Android in Robolectric](android/compare/README.md) | 21 | 143/143 |

The separate [Linux interaction checks](desktop/README.md#compare-clicks)
matched **172 of 172** frames across eleven apps with normal redraws.
All 172 also matched with full redraw enabled. Tier2 Text has shown
some variation between Rust runs on one line after changing widths.
The Linux rows in the table cover selected states of all 26 apps that
Rust accepts on Linux.
The Shop comparison requires `SAMPLE_DATA=0` and uses the offline failure
screen. Fieldbook starts after folder selection. Terminal uses one pane.
See [remaining Linux comparisons](desktop/README.md#remaining-linux-comparisons).

Only the [Sentry example](desktop/README.md#sentry-local) opts into the
local reporter. A Contract needs both the `local/reporter` package and
`startReporting()` to enable it. The C23 adapter sends events only to
`127.0.0.1:48761`. The other 38 originals build without it.

### Standalone Contracts

Each file from [contract/corpus](../contract/corpus) is checked as an
isolated application, including fragments that lack an application root.
Both compilers receive the same manifest and any required relative import.
An agreement can mean that both reject the file.

| Host | Both accept | Both reject | Only Rust accepts | Only C23 accepts |
| --- | ---: | ---: | ---: | ---: |
| Web | 35 | 30 | 0 | 0 |
| Linux | 29 | 36 | 0 | 0 |
| Android | 51 | 14 | 0 | 0 |

The [native audit](tests/native_corpus.py) also compiled the C model for
all 29 Linux and 51 Android acceptances. It fails on a disagreement.
The [Web publication tests](COVERAGE.md#standalone-compiler-fixtures)
cover startup separately. Five additional experimental Web builds
remain outside the accepted set.

```sh
make -C c23 check-contract-web RUST_EXACT=/absolute/path/to/exact
make -C c23 audit-contract-native RUST_EXACT=/absolute/path/to/exact
make -C c23 test-native-corpus
```

The Android suites supply local implementations to the original
Contracts below. They exercise both the C model and Android widgets.
These tests do not compare pixels with Rust.

* **Data and actions.** `empty-list`, `instance-args`, `instance`,
  `list-construction`, `lists`, `now-screen`, `records`, `routes`, `search`
  and `use/app` call [app operations](android/tests/WorkerFixture.java).
  Tests check list reordering, action parameters, nested records, mutation
  results and changes to route arguments.
* **Drawing.** `canvas`, `surface-empty`, `surface-named`, `surface-short`
  and `surface` use [app-supplied views](android/tests/SurfaceFixture.java).
  Tests check arguments, messages, data updates, drawing and teardown.
  The [row test](tests/surface_rows.py) also checks arguments inside a
  repeated component using the engine's original test source.

Seven further [model checks](Makefile) cover `let` and `segments` on both native
hosts and `accessibility`, `tabs` and `insets` on Android. GTK and Android
also exercise the `read` button against actual widget dimensions. The GTK
test changes the allocation before the second press. The tests cover
button actions reading `frame()`. They do not establish intrinsic size
measurement or geometry reads from every event source.

The segment tests supply synthetic viewport data. Native adapters still
need fold sensors and full layout support for segmented screens.
The Android button tests exercise the original `accessibility` and `tabs`
Contracts. They check the dimensions and pixels of three nested symbols,
the counter and the selected tab. The [image tests](android/tests/README.md)
also check the generated path and fill mode of all 99 built-in symbol
roles against the Exact schema. This covers literal image sources and
a switch between two declared symbols and a URL. A name supplied only
by a server or assembled at runtime may have no path in the app.

### Logical spacing

The [Web](tests/logical-box.mjs), [GTK](tests/logical-box-gtk.c) and
[Android](android/tests/LogicalBoxFixture.java) tests check six rectangles
from the [Rust layout test](../engine/core-engine/tests/layout_env_1245/inline_sides.rs).
They check the initial layout, reverse the writing direction and restore
it. Android also resizes the parent from 200 to 150 units to check that
the percentage offset changes while the fixed offset stays constant.
These geometry checks are separate from the screenshot counts above.

The [native tests](tests/native_box.py) include the upstream
[spacing shorthands](../contract/cli/tests/it/llp1261.rs), live values,
class overrides and a [Duo Lab](../apps/duo-lab/scroll-policies.contract)
fallback. On each native target both compilers accepted five cases and
rejected 59 invalid combinations. To compare with a local Rust compiler
and run the C23 layout assertions, run the following from `c23/`.

```sh
make build/contract
python3 -B tests/native_box.py build/contract --rust ../target/host-dev/contract
```

On GTK and Android, the tested absolute positioning case uses one
inline offset on a direct child of a relatively positioned container.
The checks do not cover two opposing offsets, virtualized containers,
percentage padding or centering with automatic margins. Native spacing
uses the authored fallback in `var()` when a CSS variable is unavailable.

### Input fields

The original [password field](../host/windows/tests/password.contract)
and a [dynamic field](tests/input-hints.contract) exercise masking across
Web, Linux and Android. The latter switches between a password and visible
text with the phone keyboard requested. Both states retain the draft.
Android also checks the selection and requests no personalized keyboard
learning while masked. GTK 3 lacks the extra private hint available in GTK 4.

The [Web tests](tests/input-hints.mjs) cover live `autocorrect` settings
and the original [writing suggestions fixture](../web/tests/support/writing-suggestions.mjs).
Both publishers passed the same four Chromium scenarios. Linux and Android
reject `writingsuggestions`, as their upstream hosts do.

### Additional Web sources

The C23 compiler accepts the same 223 sources as Rust in the
[254-file Web survey](COVERAGE.md#standalone-web-sources).
All 223 produced identical first frames in the Chromium comparison.
The tests cover 93 of those files with interactions as well.
The separate [engine survey](COVERAGE.md#engine-web-fixtures) covers all
67 Rust-accepted first frames, another 22 frames after interactions and
34 request scenarios per engine. The compilers agree on all 93 inputs,
including 26 refusals. A separate test also checks a design token with
the original `app.forma`.
The [host input survey](COVERAGE.md#host-inputs-on-the-web) compares
34 more Contracts from Linux and Android as isolated Web inputs. All
21 accepted sources matched in Chromium across 56 frames.
An [additional survey](COVERAGE.md#other-example-entry-points) checks
12 example roots in files with other names, including the text, language
and editable record examples. It covers 11 matching opening views and
one shared refusal on the Web.

Compare [first builds and disk usage](COLD_BUILD.md) on Web, Linux and
Android. See [C23 builds after edits](COLD_BUILD.md#rebuilding-the-same-c23-app)
and [Web output sizes with prebuilt tools](PERFORMANCE.md).

## Build an app

Run from the repository root with GNU Make 4.3 or later and GCC 14 or
Clang 19. Paths passed in APP are relative to c23/ or absolute. Omit APP
for Hello. Finish one build before selecting another app in this checkout.

~~~sh
make -C c23 headless APP=../apps/apple-navigation/app.contract
c23/build/exact
make -C c23 web APP=../apps/apple-navigation/app.contract
make -C c23 linux APP=../apps/apple-navigation/app.contract
c23/build/exact-linux
make -C c23 android APP=../apps/apple-navigation/app.contract
~~~

* Web uses Clang with wasm32, wasm-ld and Bun. Open
  c23/build/web/index.html after building. It is a
  standalone document for the top-level examples. Hello ships static
  HTML. Interactive documents embed C23/Wasm and the browser adapter.
  For the nested static blog, publish the entire `build/web/` directory
  from a fresh build at the root of an HTTP site. Its article links
  use absolute paths and each article has its own index.html.
* [Linux](desktop/README.md) uses GTK 3, pkg-config and libcurl for HTTP
  examples. A GTK display or Xvfb is required.
* [Android](android/README.md) uses JDK 17 or 21, SDK platform 35,
  build tools 35.0.0 and NDK r28c. Set ANDROID_HOME and ANDROID_NDK_HOME.
  The debug APK is in c23/build/android/arm64-v8a/exact.apk. The samples
  share the package dev.exact.c23, so installing another replaces it.
* [Windows](desktop/WINDOWS.md), [macOS and iOS](apple/README.md) are
  experimental. They have no device or visual parity results here.

The Make targets select the platform for local imports marked `by platform`.
For example, the Web build reads the shared Caltrain deck, including its
bundled iframe. Android reads the Android sibling. The headless build and
hosts without a deck renderer use the Android card for this example.
Use `build/contract --target linux app.contract` from c23/ to inspect
the generated Linux header.

To check a Contract for known host restrictions without emitting a header,
run `make -C c23 check HOST=linux APP=../apps/hello/app.contract`.
This uses the C23 compiler alone. It checks a subset of the same rules
as Rust's `exact check`. The normal build targets still allow C23
extensions. See [host compatibility checks](COVERAGE.md#nested-compiler-comparison)
and the [39 original apps](COVERAGE.md#top-level-compiler-comparison)
for the results. A passing check does not guarantee that a custom
TypeScript worker, external service or native module has a C implementation.

## Stocktake dependencies

For Web, run `(cd apps/stocktake && bun install --frozen-lockfile --ignore-scripts)`
before building Stocktake or running all Web tests. For Android, follow the
[ZXing instructions](android/README.md). For Linux, see the
[QR and camera dependencies](desktop/README.md#stocktake).

## Test and measure

~~~sh
make -C c23 test
make -C c23 test-corpus
bun install --frozen-lockfile
make -C c23 audit-web WASM_OPT=-O0
CHROMIUM_PATH=/usr/bin/chromium make -C c23 test-web
xvfb-run -a make -C c23 test-linux
make -C c23 examples
~~~

The test target checks the compiler and exercises the original apps.
Run `make -C c23 test-compiler` for the smaller suite covering imports,
variants, Unicode text operations, persistence, HTTP queues and pure
assertions from Shop and Caltrain.
To run pure, single-line assertions for another app with the test compiler,
use the following commands inside `c23/` after building `build/contract`.

~~~sh
mkdir -p build/check
build/contract --test-asserts ../apps/caltrain/app.contract > build/check/app.h
clang -std=c23 -DEX_TEST -Ibuild/check exact.c headless.c -lm -o build/check/run
build/check/run
~~~

Normal builds omit those assertions. Component assertion scenarios
require the upstream tools.

The corpus target runs the original inline tests under `semantics/corpus`. Supply `RUST_EXACT=/path/to/exact` to
run the shared cases in both engines. The command reports cases that
run only in the C23 inline test runner separately.

To compare the initial Web views from the standalone `contract/corpus`
fixtures, run the following with the original CLI and Chromium installed.
The command stores both PNGs per fixture in `c23/build/contract-screens/`.

~~~sh
CHROMIUM_PATH=/usr/bin/chromium make -C c23 compare-contract-web \
  WASM_OPT=-O0 RUST_EXACT=/absolute/path/to/exact
~~~

To compare the original `web/tests` programs and the nested examples
under `apps/`, run the following commands in sequence from the repository
root. The control group also includes examples with their original design,
local packages and stream declarations. Install the upstream TypeScript
tools for the Rust package build. See [the comparison method](COVERAGE.md#standalone-web-sources)
for the exact coverage and individual commands.

~~~sh
export RUST_EXACT=/absolute/path/to/exact CHROMIUM_PATH=/usr/bin/chromium
make -s -C c23 compare-web-controls WASM_OPT=-O0
make -s -C c23 compare-web-frames WASM_OPT=-O0
make -s -C c23 compare-nested-web WASM_OPT=-O0
make -s -C c23 compare-engine-web WASM_OPT=-O0
make -s -C c23 compare-host-web WASM_OPT=-O0
~~~

For a [compiler comparison](COVERAGE.md#nested-compiler-comparison)
across Web, Linux and Android on the same 63 nested apps, run
`make -C c23 build/contract` and
`python3 c23/tests/nested_targets.py c23/build/contract --rust "$RUST_EXACT"`.
This check needs the upstream TypeScript tools for the Linux data example.

After [setting up Robolectric](android/tests/README.md), run
`make -C c23 test-android` to test all 39 apps with C23 through JNI.
Tests use controlled responses for sample
addresses such as products.example and list.example. These domains do not
provide live data. The image fixture also uses reserved loopback port 1.
The separate [Android screenshot check](android/compare/README.md) compares
Hello, Apple Tabs, Apple Alerts, Apple Fields, Apple Gestures, Apple List,
Apple Text, Apple Vectors, Apple Appearance, Forma Starter, Product Tabs,
Apple Images, Apple Navigation, Koma, Notes, SDUI Demo, Studio, Process Identity,
Frame, Stocktake and Sentry against the Kotlin renderer and Rust JNI.
All 21 matched in 143 states, including the keyboard
and autofill settings on visible native fields. SDUI Demo covers the
artifact preview with the sandbox closed. Sentry covers the ready screen
with an offline initialization reply. Koma uses an in-memory response
for the test window and captures no display. The four [Files diagnostic states](android/compare/README.md#files-diagnostic)
are excluded because the native Rust loader refuses `href="#reader"`.
See the [four other Android apps](android/compare/README.md#apps-awaiting-a-visual-comparison)
that pass both compiler checks and still need a visual comparison.

The examples target checks every top-level application except the three
game HUDs and fails if any entry cannot launch. A launch only
checks initial rendering. Inspect [coverage](COVERAGE.md) for the distinction
between launch, behavior and visual comparison.

## Persisted state

Root state marked `persist` uses JSON values and the Exact 3 field keys.
Give the app a stable ID in app.json to isolate its fields. Apps without
an ID share an empty identifier in the default key. A refused action
does not save partial changes. Invalid fields keep their initial values.
Tests cover scalar values, string enums, optional fields, lists and
nested records within the C runtime's size limits.

Web uses localStorage by default and listens for changes in other tabs.
The manifest's `web_settings` can specify a versioned namespace, window
scope and paths to older values. Linux stores private files under the
user data directory. Android uses SharedPreferences. The experimental
Apple and Windows adapters use NSUserDefaults and the user registry.

On Linux, [Notes](desktop/README.md#notes) loads the seed declared in
`host.linux.local` and saves edited titles in a private C23 record.
No server is required. The Rust database is separate.

Linux also runs the unchanged [local Notebook](../apps/notes/fixtures/local/app.contract)
with a device collection, virtualized keyed rows and atomic batches
of `add`, `put`, `set` and `remove`. The C23 snapshots live separately
from Rust data. See [storage limits](desktop/README.md#local-notebook)
and [comparison results](COVERAGE.md#local-notebook-on-linux).

The separate [account Notes](../apps/notes/release/app.contract) example
uses OAuth sign-in with a loopback test issuer and a protected collection
per account on Linux. [Build the package or run isolated tests](desktop/README.md#account-notes).
Web and Android reject this example in both implementations.

## Build options

For faster iteration, disable optimization for the app. Changing these
flags rebuilds the selected artifact. Build one target at a time.

~~~sh
make -C c23 web APP=../apps/duo-lab/app.contract WASM_OPT=-O0
make -C c23 linux APP=../apps/duo-lab/app.contract CFLAGS="-std=c23 -Wall -Wextra -O0"
make -C c23 android APP=../apps/duo-lab/app.contract NDK_OPT=-O0
~~~

Web defaults to -Oz. Android defaults to -Oz except for Duo Lab, whose
large render functions take longer to optimize. Pass NDK_OPT=-Oz to
shrink its native library. Linux defaults to -Os.

To measure a clean build, use a new checkout with dependencies installed.
Measure wall time and both the entire build directory and deployed files.
The standalone Web output is index.html. The intermediate Wasm and compiler
belong to the build directory. For native builds, measure the executable or
APK separately. No speed or size advantage over the upstream build has been
established across the full set of apps.

Studio uses the original loopback endpoints. The tests intercept them.
When the Studio server serves the page, it supplies browser session
authorization. The native hosts do not set a bearer token. Real writes
to a server that requires one will be refused. The test harness verifies
both structured application refusals and HTTP error handling.

## Device and service coverage

The [coverage list](COVERAGE.md) tracks checks against the original apps.
Camera, clipboard, capture and network tests use controlled inputs. The
Linux desktop, browser and Android implementations have different platform
permission dialogs and available capture surfaces.

* Frame includes the example landscape for use without a camera. On the
  Web, use browser permissions to adjust camera access. There is no
  standard Web API for opening the system settings panel.
* Navigation Forms uses the original inventory API on 127.0.0.1:43189.
  The C tests supply sample responses for edits, conflicts and retries.
* Koma uses the active app window on Android, a user-approved surface on
  the Web and the interactive desktop screenshot portal on Linux. Its
  shortcut is local to the app. The Windows sample's global shortcut
  and simultaneous all-monitor capture are outside these checks.
* Web apps can import scalar `read` functions from a `local/name` package
  listed in `app.json`. Declare each function on one line in
  `modules/name/module.contract` and export it from `modules/name/web/index.mjs`.
  The [Cards fixture](../web/tests/fixtures/local-read) shows the layout.
  This path accepts strings, numbers and booleans. Pass arguments in
  declaration order. The C23 runtime checks replies and ignores stale
  results. Custom native implementations and non-scalar signatures need
  separate support. The paired Rust test uses the upstream TypeScript
  tools via `EXACT_TS_TOOLS_DIR` or the default cache.
* Web [server-sent events](../web/tests/fixtures/live-replies) use
  `event_streams` in `app.json` and a GET source from the serving origin
  or HTTPS. The browser requests `text/event-stream` without credentials.
  C23 validates each JSON event before applying the declared root action.
  Closing, cancellation, idle deadlines and manual refresh are covered.
  This path excludes automatic reconnect, WebSockets, NDJSON and
  per-row subscriptions. The example also opts into live Markdown.
* [Sentry](../apps/sentry) is an optional checkout example. The C23
  reporter requires both `local/reporter` in the manifest's `packages`
  and a `startReporting()` resource. The compiler rejects this resource
  without the package. Building other apps does not turn on reporting.
  The adapter sends the example's envelopes to `127.0.0.1:48761` only.
  Start the receiver as described in the [sample guide](../apps/sentry/GUIDE.md).
  The receiver must be reachable at loopback on the runtime device.
  The C adapter covers display transactions, coupon errors, anonymous
  messages and linked feedback. SDK profiling, replay, native symbol
  upload, logs, metrics and offline queues are not implemented.

## Declared HTTP requests

The Web target reads `timeout` in milliseconds on an API or source.
An individual source can override the API default or use `timeout none`.
The deadline includes reading the body. A timed-out request reports
`timeout` and an offline request reports `offline`. The original
[timeouts example](../engine/core-engine/tests/timeouts/app.contract)
exercises these settings, live reads, pagination and failure handlers.
See the [supported forms](COVERAGE.md#engine-web-fixtures) for current limits.

The [saves fixture](../apps/web-fixture/saves/app.contract) uses a declared
HTTP source. A queued mutation can have one request in flight and 64
waiting. Each request keeps its URL and body at the time of the send.
The next request starts after the answer and any successful continuation.
The host test supplies responses locally, including offline, HTTP and
response shape errors. This queue is in memory. It applies to declared
HTTP mutations, independently of the Shop sample's local data provider.

Web also supports [parallel mutations](../engine/core-plan/tests/fixtures/declared-source.contract).
Up to 64 sends for one mutation can run concurrently. Each send has its
own body, headers and timeout. An older reply arriving last cannot
overwrite a newer result. The mutation stays pending while any send
remains active.

## Local page examples

Form Check and Reading Room bundle their original HTML and CSS. Linux
needs WebKitGTK 4.1 development files, version 2.40 or later. The Linux
suite runs WebKitGTK under Xvfb. The Web suite runs Chromium with isolated
frames. Android tests cover the WebView callbacks through Robolectric.
They do not run an actual Android browser engine. On Web, floating uses
an in-page panel. The inspector on Web and Android is local to the app.

Live Video accepts an MJPEG feed from the original loopback address,
http://127.0.0.1:8090/frames. Input stays local to the viewer. The
relay control follows the unavailable path from the macOS provider.

## Offline sample data

Use the opt-in setting for Apple List and Apple Tabs. It also applies
to Notes on Web and Android. On Linux, the Notes manifest takes priority.

~~~sh
make -C c23 web APP=../apps/notes/app.contract SAMPLE_DATA=1
make -C c23 test-samples
~~~

These builds resolve the original .example URLs inside the C runtime.
Notes uses the JSON fixtures in apps/notes/data and keeps renamed titles
in memory until the app restarts. Apple List reads the four original pages
and returns the same search fixture for every nonempty search. Apple Tabs
uses the Canvas tote response from the original Linux connected test.
Omit SAMPLE_DATA for the upstream network behavior and normal host tests.

## SDUI showcase

The default build runs the original sdui-demo Contract offline. The
screen revision, fallback toggle and counter run in C. Each stream
retains the last screen published to its own section. The Web adapter
uses the original surface, diagram and chart modules with the original
demo client and CSS. No pushes or remote server actions are sent. Strings
about Rust and HTTP in the original UI describe the upstream demo.

The serialized widget and screen fixtures in sdui-data.h were captured
once from the public reference payload builders in sdui/server/src/demo.rs
at 99e8b898b2. They contain the two X3WD widgets, six initial X3RS
skeletons, diagram and math payload, and the manifest digest. No reference
compiler or server is required to build or launch this app. On Web the
pendulum simulation runs in a sandboxed frame on request. This offline
copy omits the network probe. The native adapters show the preview and
support the specific showcase interactions implemented in C. They do
not implement a general remote SDUI engine.

For a connected Web build, run `make -C c23 web APP=../apps/sdui-demo/app.contract SDUI_BACKEND=server`.
Serve the generated page at the root of the demo server's origin so
the original Web client can use its API and streams. The C23 build
does not compile the server. The [comparison test](COVERAGE.md#web-pixel-comparison)
starts the Rust companion server and serves the generated document
through a browser route for the duration of the check.

## Fieldbook

On Linux, choose a local library folder at startup. The [GTK
host](desktop/README.md#fieldbook) also recognizes the original C23 storage path.

Each host stores notes and the last draft in a private JSON snapshot,
separate from the upstream database. The C implementation supports 512
notes, 40 per page, within a 1 MiB snapshot and 16 KiB per body. The Web
host uses storage on the current origin. Use a dedicated local origin to
keep test data separate. Both Web and GTK check for external edits before
saving. Web storage cannot guarantee atomic writes across tabs. Android
uses one window. On narrow screens the minimum layout scrolls horizontally.
The Markdown preview supports a subset of formatting.

## Files

Choose a directory to browse it read-only. A browser may require an
explicit click to open the picker. The adapters return opaque IDs and
local metadata. The C runtime handles ordering, pagination, focus,
selection, keyboard navigation and previews. It accepts up to 1,024
entries, 128 per page, within a 1 MiB metadata reply. Text search and
preview cover UTF-8 .md and .txt files up to 12 KiB. Name comparisons
fold ASCII and common Latin letters. Available still image codecs vary
by platform. These hosts do not offer write access to the directory.

## Sheet

The host runs the original calculate and sortRows exports from
apps/sheet/app.ts. The compiler generates the interface, controls,
selection and revision history in C23. Use Bun on the build path for
all three platforms. Linux requires javascriptcoregtk-4.1. Android uses
a local, network-disabled WebView. Test doubles cover Android callbacks
without a device. The engine accepts CSV or TSV input up to 64 KiB, 26
columns, 4,096 rows and 6,144 cells. Use Stock.tsv for the bundled demo.
The C adapter caps a calculation reply at 4 MiB. The set of inputs whose
numeric summaries fit the C formatter is smaller than in TypeScript.

## Shop

The default build uses the original screens and local JSON catalog. Browse the
four collections, search for Jacket or enter JKT-12, choose a finish
and adjust quantities in the basket. Each collection uses the same
84-item sample. The demo keeps the source order for best sellers.
Only two products have bundled detail records. The other products
show the app's error view. Remote image URLs have offline placeholders.
The in-memory basket holds four lines of up to 99 units each. Checkout
and live orders are disabled.

For the [Linux Home request](desktop/README.md#shop), set `SAMPLE_DATA=0`.
The original API URL uses a reserved domain. Run `make -C c23 test-shop-home`
to test retry, stale responses, invalid JSON shapes and recovery with local data.

## Caltrain

The C data source reproduces the nine stations, fixed location,
service intervals and starting time from apps/caltrain/data. The timer
advances the demo schedule with elapsed time. There is no GPS access or
live transit feed. The map interpolates the next northbound train. The
three material effects approximate the original shaders. The GTK cards
use the projected hit boxes with upright text.

The Web host embeds the local deck page with a restricted message
bridge. Linux and Android use the original DeckCard fallback. Android
can show a departure notification. Tests simulate acknowledgments and
also exercise service alerts at the C boundary. The port omits the
system widget, service alert delivery and hot updates.

## Duo Lab

The seven tabs use the original screens and deterministic local data.
Try selecting an article, resize across 700 logical pixels, then open
Panes and edit the draft. Next and Back preserve it. In Combos, drag
the Note handle or use Measure positions in Geometry. The frame readings
come from the current host. UIKit view hierarchies and some system bar
and keyboard metrics are unavailable. The Images list is empty in the
public sample. Edge Art still uses the bundled landscape.

Web observes viewport segments and embeds the original guide controls.
Linux can simulate the two folds with Control+2 and Control+3. Control+1
restores a continuous view. The Android tests supply the segments. No
folding hardware was used. See the host guides for differences in the
safe area probes and native views.
