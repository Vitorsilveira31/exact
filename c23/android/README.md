# Android

The host that this page describes is no longer in the tree. The C23 engine
is meant to run under the project's own Kotlin host, which stays unchanged.

The Activity creates Android views for the compiled Contract. Taps and edits
run the C23 actions through JNI on the UI thread. One process owns one document.
An `input` handler runs on each edit. A `change` handler runs on the editor
action or loss of focus. Rotating the device recreates the views and keeps
the committed C state. Process death resets it. Rows and columns use
LinearLayout inside a vertical ScrollView. FrameLayout holds overlaid
route panels. The C runtime selects the visible panel and current visit.
The default app comes from the original `apps/hello/app.contract`.

On Linux or macOS, install a JDK (17 or 21), Make, zip, a host C23 compiler,
and the Android SDK with these packages. Run from the repository root.

```sh
sdkmanager "platforms;android-35" "build-tools;35.0.0" "ndk;28.2.13676358" "platform-tools"
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/28.2.13676358"
make -C c23 android
adb install -r c23/build/android/arm64-v8a/exact.apk
adb shell am start -n dev.exact.c23/.Main
```

Set `ANDROID_HOME` to the SDK directory before running these commands.
With SDK platform 36 and Build Tools 36.0.0, pass
`SDK_PLATFORM=android-36 BUILD_TOOLS=36.0.0` to Make. The manifest still
targets API 35. The [manifest rule](manifest.awk) selects permissions,
receivers and document types from the compiled Contract.

The NDK uses `-Oz` for size. Duo Lab defaults to `-O0` to speed up compilation
of the generated code for its thousands of nodes. To prioritize APK size for
that example, run `make -C c23 android APP=../apps/duo-lab/app.contract NDK_OPT=-Oz`.

## Text layout

On API 31 and newer, a document with `text-wrap="balance"` measures supported
labels in logical units. LineBreaks uses the platform line
boundaries and the shaping advances. It balances up to six lines with at most
256 break opportunities. Longer paragraphs use greedy wrapping.
LogicalText orders bidirectional runs on each line,
applies explicit line heights and centers text using its shaping advance.
GlyphLine draws the glyphs at display density.
LogicalColumn carries fractional heights through
vertical layout and divides a width deficit among fit-content labels.

API 30 uses the system text layout. Letter spacing, preserved
whitespace, truncated lines and bidirectional text with styled spans also
use the system layout. Text selection requires
`user-select="text"` on the label or an ancestor. A descendant can
opt out with `user-select="none"`. Selection in a styled
paragraph uses Android's native layout, so line breaks can change during
selection. See the [emulator comparison](compare/README.md#tier2-text-on-an-android-emulator)
for the scope of the pixel tests.

## App-provided Android code

To supply a canvas renderer or local data operations, pass one Java 11 source
file by absolute path. Declare a public `dev.exact.c23.ExactApplication` that
extends `android.app.Application` and has a public no-argument constructor.

```sh
make -C c23 android APP=../contract/corpus/canvas.contract \
    APPLICATION_SOURCE=/absolute/path/to/ExactApplication.java
```

Implement `ContractSurface.Provider` to supply a native
view under a canvas's Contract children. Return `null` for unhandled names.
For local operations implement `ContractWorker` and
return JSON from `invoke(String operation, String arguments, boolean mutation)`.
The arguments form a JSON array. Return `null` on failure. Both interfaces
can share the same Application. Omit `APPLICATION_SOURCE` to build the default
APK again without cleaning the build directory.

The C model calls the worker synchronously on the UI thread. Keep operations
short and local. A resource reuses its response while the argument array
stays the same. A changed argument or a reopened condition triggers a new
call. A mutation captures its arguments during the action. Queued sends,
parallel sends and chained completions are outside this adapter's scope.
The adapter does not compile an app's TypeScript or Rust implementations.
The worker tests show how to supply operations.

The surface tests show how to receive a
canvas's ordered arguments and send messages to the Contract. The channel
delivers updates on the main thread and stops when the canvas closes.
Omitting a renderer leaves the drawing area empty and preserves its
Contract children. The C23 host does not load third-party GPU modules.

The standard model limits each worker argument array to 4,095 UTF-8 bytes.
Worker replies and surface updates use the model's bounded JSON reader,
normally 65,535 bytes and 1,024 values. The host checks record fields and
rejects duplicate keys. A missing or invalid response fails the resource
or mutation. A rejected surface update keeps the previous projection.

## Exact 3 examples

Android masks password fields even when the contract requests a phone or
email keyboard. A password with `inputmode="numeric"` uses the secure
numeric keyboard. The host asks the IME to disable personalized learning
for passwords and preserves the selection when a field changes type.
Plain text defaults to sentence capitalization and a Done action.
Search inputs use Search and text areas keep Enter. Autofill uses the
field name after any section and contact qualifiers. The widget tests
cover email, passwords, one-time codes and postal addresses.

See [Android rendering comparisons](compare/README.md) to run the original
Rust and C23 implementations on the same Robolectric content surface.

Pass `APP=../apps/apple-vectors/app.contract` to Make for Apple Vectors.
Its inline icons use the canvas foreground when `currentColor` has no
explicit value. Circles and elliptical arcs use the same cubic segments
as the reference. The Android widget tests check light and dark colors.
Apple Text uses Material heading sizes and line heights, including the
24 sp line height inherited from `-exact-body`. Forma Starter inherits
the platform's button colors and icon size through its Forma dials.

With NDK r28c, `-Oz`, ARM64 and debug signing, the eleven APKs below
passed signature verification. All use the same application ID, so
installing another example replaces the current one. The APK size
includes alignment and signing. The uncompressed DEX is 576,068 bytes
except in Stocktake, where it is 1,112,372 bytes including ZXing. Only Frame and Stocktake
declare `CAMERA`. Only Sentry declares `INTERNET` in this set.

| Example | APK bytes | `libexact.so` bytes |
| --- | ---: | ---: |
| Product Tabs | 655,882 | 58,928 |
| Apple Appearance | 672,266 | 72,624 |
| Apple Vectors | 664,074 | 65,280 |
| Apple Text | 664,074 | 64,128 |
| Forma Starter | 664,074 | 64,928 |
| Koma | 664,074 | 64,368 |
| Files | 811,530 | 214,856 |
| Process Identity | 659,978 | 60,568 |
| Frame | 676,362 | 77,264 |
| Sentry Local | 672,266 | 75,312 |
| Stocktake | 1,200,650 | 78,624 |

The Android adapter uses platform text measurement, inline spans, native
selection, labeled tabs, text fields, overlays and scroll views. Dialog
cancellation respects the Contract's `preventDefault()`. Android provides
its own fonts, controls, keyboard dismissal, drawing and symbol artwork.
Product Tabs keeps Android radio buttons and progress accessibility
semantics while drawing the selected filter, tab underline, loading ring
and upload track with the Android palette. Its relative returns link has
no local screen. In Apple Appearance, the grouped list uses the Android
reference's inset card, heading metrics and scrolling behavior.

Process Identity generates a random UUID on first read in the current app
process. It keeps no identifier on disk and needs no network permission.
Apple Tabs uses its declared HTTPS source. The Apple Images fixture reads
its embedded PNG and restricts plain HTTP to the original loopback origin
`127.0.0.1:1` with five paths for the rows and images. A stock installation
without the fixture server will display the error state for remote images.
Decoded images with the same URL share a request and an in-memory cache.
Changing the source or removing all consumers cancels pending work.
The [widget tests](tests/README.md) supply both apps with synthetic replies.

Surface Meter draws directly into an Android Canvas. Pointer-down messages
and incremental two-finger distances go to C. The displayed fill follows
the zoom, while the accessibility value reports the unscaled input level.

Apple List defers its search until 300 ms after the latest edit. Dismissing
the field cancels an outstanding timer. Android mounts only the rows in
the visible part of the list and asks C to handle the edge when the last
row enters the visible area extended by half a viewport.

Apple Navigation dispatches internal links through the Contract's navigation
handler. The main screens display the authored heading and status icon in
the column. System Back returns to the previous visit. Tapping the sheet
header changes between the initial and large heights. A vertical swipe on
the header expands, lowers or dismisses the sheet.

Studio fills the width with equal columns at a minimum of 16 rem per cell
when space permits. The native client accepts the board read, card selection,
deselection and edit calls on the declared 127.0.0.1 port 4740. It does not
inherit a browser session or sign in to the Studio server. The offline tests
supply a simulated peer and cover a refused request, edit JSON and polling.

Apple Gestures tracks swipe resistance and thresholds, pinch and drag,
the hold sequence, height stops and nested sheet scrolling in Android.
The C actions receive the release values in logical pixels and own the
next positions. A one-finger photo transform starts at the first move
that reaches Android's touch slop. The example's small reorder lists
mount all compiled rows in a clipped scroll view so a drag can target
a row outside the initial viewport. The preview draws over the page.
C validates the keys and the destination group before changing either
list. Template-backed lists retain their window of mounted rows.

Stocktake requires the original [ZXing Core 3.5.3 JAR](../../apps/stocktake/README.md).
Set `ZXING` to its absolute path or place it in the labels provider directory
as described in the example. The build checks the SHA-256 digest before
using the JAR. Only Stocktake includes these scanner classes.

```sh
make -C c23 android APP=../apps/stocktake/app.contract ZXING=/absolute/path/to/core-3.5.3.jar
```

Stocktake requests camera permission after a tap on Scan label. Camera2
uses the rear camera at 640 × 480 and ZXing reads the luminance plane.
The camera closes on the first decoded label, cancellation or pause.
Frames are never stored. The C tally validates and sorts the counts and the
Android host saves them in a private atomic file. Manual entry also works
on a device without a camera.

Badge extends the example to Android using the GTK provider's original
Midnight drawing, 960-pixel square, quarter turns and 1–4× zoom range.
The editor accepts touch, pinch, keyboard arrows and a mouse wheel.
The preview decodes only tokens from this process.

Frame uses the original 900 × 1200 sample landscape without camera access.
The Camera2 path uses the rear camera, a cropped TextureView and optional
autofocus regions. A still stays in memory until retake or Activity
destruction. Pausing hides the preview and closes any camera session.
The color sampler averages the nearest 5 × 5 pixels before adding overlays.
No image file is written.

Navigation Forms keeps a separate scroll area above the tabs. The
Contract owns the draft per visit and the discard prompts. Readonly
fields stay out of the focus order until the item arrives. The client
accepts only GET on `/api/items` and GET or PATCH on `/api/items/{id}`
at the declared loopback address `127.0.0.1:43189`.

Koma keeps the original button and shortcut. Android restricts this
experiment to the foreground Activity's content. PixelCopy samples that
window once, releases the bitmap and reports the window size and density.
The host never captures other displays or apps and saves no screenshot.
Control+Shift+PrintScreen works when Android forwards the key to the app.

Sentry Local posts only the checkout demo envelopes authored in C to
`127.0.0.1:48761`. This includes the original sample's synthetic customer
and any feedback entered explicitly. The host supplies event IDs and clock
values. It does not collect device data or follow redirects.

Form Check and Reading Room use the HTML and CSS compiled into the C
document. WebView network, file and content access are blocked. Form Check
passes only ID-based operations to the local form. Reading Room has four
tabs, local navigation, find, focus, visibility, an in-memory comparison
image and a detachable Android dialog. Its inspector shows the current
document source in the pane. Remote WebView debugging stays disabled.

Live Video reads MJPEG only from `http://127.0.0.1:8090/frames`.
JPEG frames are capped at 8 MiB, 8192 pixels per side and 16 megapixels.
Pause and backgrounding close the socket. Pointer actions update the
local Contract. Relay reports the original unavailable state. Android
does not look up input tokens or forward keyboard or pointer data.

Surface Terminal draws the sample's generated log with Android Canvas.
Each of the four active panes has its own scroll and zoom state. A fifth
pane reports the capacity limit until a slot becomes free. Measure draws
the 200 by 60 grid on animation frames. Timing reflects this Android
renderer. The sample never starts a shell.

Web Fixture presents the article as a scrollable Android document. Local
links update the same navigation stack as the Contract. A fragment scrolls
to the matching section and a local path such as `/products?category=storage`
can be passed as an explicit launch intent's data. The Activity takes its
title from the active page metadata. The two bundled SVG drawings use
Android paths, solid fills and strokes. The lazy illustration is parsed
when first drawn. The feed and the address check stay local.

Notes uses the declared `https://notes.example/notes` catalogue. The
Android transport permits PATCH with a JSON body only for an individual
numeric note on this reserved example domain. Back cancels the previous
read. The widget tests inject the original JSON data over mock connections.

Local Chat starts disconnected. Connect requests Ollama's model catalogue
at `127.0.0.1:11434/api/tags` on the Android device. Review shows the
outgoing messages before Send once posts them to `/api/chat`. Any program
listening on that port can read them. The transport uses a direct socket
without redirects or credentials. Stop closes a pending stream. The
60-second read timeout applies between chunks.

The Android document picker chooses destinations for explicit saves.
Formatting covers headings, list markers, emphasis and code, with no HTML
or remote resources. Wide action bars scroll horizontally on small screens.

Chat history asks Android's document picker for a JSON conversation.
The reader accepts up to 1 MiB from the selected content URI and stores
no persistent grant. Cancel and use Try again to choose another file.
Timeline, thread and matching lines mount only the visible rows, with
extra layout space for wrapped text. Embedded PNG, JPEG and WebP data
use the local decoder. No URL is fetched from a conversation.

Player asks for one to 32 local, seekable WAV, MP3 or MP4 files via the
system picker. Each file must have a known size of at most 64 MiB. Android
keeps the selected file descriptors for this session and passes opaque
track IDs to C. Save playlist opens a second picker and writes a UTF-8
M3U8 using only the original filenames. Export requires distinct, plain
filenames. Keep the playlist in the same directory as its tracks.

SDUI Demo uses the bundled local showcase. C maintains the feed,
counter, fallback, mortgage values and quiz. Android retains the
scratchpad across feed revisions and draws the chart, math and diagram
with native views. The feed headings are the original demo strings.
No server is launched. The artifact route shows the Contract's closed
preview without creating a browser. This host implements the bundled
widgets only and cannot execute arbitrary remote widget documents.

Fieldbook stores the library and pending draft in a private, atomic JSON
file of at most 1 MiB. Each text field accepts up to 16 KiB in UTF-8.
The three columns scroll horizontally on smaller screens. Android keeps
one document per process, so New Window is disabled. Keyboard shortcuts
accept Control or Meta. Markdown preview uses the local text formatter.

Files starts with Android's local folder picker. The provider uses temporary
read access within that tree. It gives C opaque identifiers, lists up to
1,024 direct children per directory and keeps at most 16,384 handles in the
session. Text search and preview read plain UTF-8 Markdown and text files
up to 12 KiB. The reader strips a leading UTF-8 byte order mark, rejects
binary control characters and shows paths relative to the chosen tree.
Search excerpts start up to 16 code points before a match and contain up
to 160 code points of the text. Photo preview accepts up to 8 MiB and 40 megapixels, samples
large images for display and uses the device's available decoders. Virtual
and partial documents are skipped. A long press opens the entry menu.
The search field and ellipsized labels shrink before fixed-width actions
overflow. The preview link dispatches its local action even when the
fragment appears after the initial render.
The [layout diagnostic](compare/README.md#files-diagnostic)
explains the native Rust loader's restriction on fragment links.

For Sheet, install Bun or set `BUN` to its executable path. Only this APK
packages `assets/sheet.js`, compiled from the original `apps/sheet/app.ts`
and `Stock.tsv`. A private Android System WebView runs its calculation and
sort functions with network, file and content access disabled. C manages
the grid, selection, edits and undo history.

Launch the app icon to start with Stock.tsv. To open a local table, close
the current sheet and use Android's Open with action on a CSV or TSV
document. The sender must grant temporary read access to a content URI
with MIME type `text/csv` or `text/tab-separated-values`. The input limit
is 64 KiB of UTF-8. Save a copy opens the system destination picker.

Shop uses the original local catalog data. Search accepts names or item
codes. The native item-entry field also works without the catalog. It
submits on Search, the keyboard action or Enter. The gallery keeps its
selected image on resize and starts from the first image on a new visit.
The catalog supports paging and sorting, product variants and an in-memory
cart. The fixture provides reserved-domain image URLs without local photos.
Android keeps the image dimensions, backgrounds and accessibility labels.
Checkout is disabled. No Internet permission is needed.

Caltrain uses the example's seeded station and departure times. The station
picker, search, appearance controls and departure board are Android widgets.
Native Canvas draws the sky, station line and moving train behind them.
The card deck uses the original spring parameters and perspective projection.
The Android deck route shows the bundled Contract card. Following a departure
uses the optional notification permission. The service alert has no Android
notification mapping. No location or Internet permission is needed.

Duo Lab uses a continuous Android viewport by default. Fold and Panes
switch between stacked and side-by-side layouts at 700 logical pixels.
The test harness can also supply two horizontal or vertical segments.
Automatic hardware hinge reporting and UIKit-specific layout policies are
unavailable. Images has no photo rows in the original public data.

The Note sheet uses the Contract's resize action. Geometry reports measured
Android positions relative to the viewport. Guide controls use Android
widgets. Native Views embeds the original local inset probe inside an
isolated WebView with no file, network or content access.

## Verification

[Run the widget tests](tests/README.md) with the original example Contracts.
The offline suite includes simulated HTTP replies, native vector and bitmap
rendering, interactive controls, navigation, text reflow and multi-touch
input. It does not establish pixel parity on an Android device.
