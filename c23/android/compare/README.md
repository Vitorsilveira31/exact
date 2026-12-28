# Compare Android rendering with the Rust host

The test compares 143 states from Hello, Koma, Apple Tabs, Apple Alerts, Notes,
Apple Fields, Apple List, Studio, Apple Gestures, Apple Text, Apple Vectors,
Forma Starter, Product Tabs, Apple Navigation, Apple Images, SDUI Demo,
Apple Appearance, Process Identity, Frame, Stocktake and Sentry.
Both JNI libraries run on Linux with the same API 35 Robolectric
native graphics backend. The Kotlin host uses the light theme from the
hybrid Android manifest and draws Rust scene deltas through ExactCanvasView.
It mounts native EditText views
through ExactFieldHost for Apple Fields, Apple List, Notes, Stocktake and Studio.
The Java host opens the C23 Activity and draws its content view.
No fixture replaces either renderer. The test supplies identical responses
in memory to both hosts and disables network access.

Follow the [widget test setup](../tests/README.md) to prepare JDK 21 and
the offline Robolectric classpath. Also install Android SDK platform 36 for
the upstream Kotlin sources, Kotlin 2.2.21, Python 3.10+ and Pillow.
Set `WIDGET_DEPS`, `KOTLINC` and `KOTLIN_STDLIB` to absolute paths when
using custom locations. Run the following at the repository root with the
Rust workspace dependencies cached. For Android workers, follow the
[upstream setup](../../../docs/site/pages/start.md) for Linux x86-64 with
esbuild 0.28.2, TypeScript 7.0.2 and `bin/exact-ts-build`. Set
`EXACT_TS_TOOLS_DIR` to the directory containing the versioned toolchain
and that binary. Set `ZXING` to the absolute path of
[ZXing Core 3.5.3](../../../apps/stocktake/README.md) if it is outside
the labels provider directory. The script checks its digest.

```sh
make -C c23 build/contract
cargo build --offline --locked --profile host-dev -p contract --bin contract
cargo build --offline --locked --profile host-dev -p exact-android-tool -p exact-core-link --bins
bash c23/android/compare/build-jni.sh
EXACT_ANDROID_JNI="$PWD/target/debug/libexact_android.so" bash c23/android/compare/run.sh
```

The [reference build](build-jni.sh) produces the ordinary Linux JNI
library, the module library under `debug/modules` and two provider
libraries under `debug/koma` and `debug/files`.
The original Rust loader checks the ordered list of app sources at boot.
The two [test providers](provider.rs) register these sources, check the
arguments and defer replies until the next owner turn. Use
`bash c23/android/compare/build-jni.sh --providers-only` to rebuild them
if the ordinary JNI library is already installed. With a custom
`CARGO_TARGET_DIR`, point `EXACT_ANDROID_JNI` at the ordinary library
in its `debug` directory. To update only the worker and native view
reference, use `build-jni.sh --modules-only`. Use `run.sh --modules-only`
with the same environment to compare the three apps that load their
original Kotlin providers (Process Identity, Frame and Stocktake).

The script asks `exact-core-link` which Kotlin palette, progress, link
and app source implementations each plan needs. It compiles each
combination once. The two linked apps also use the host's shortcut,
field command, list reveal, key route and popover implementations.
The script also reads each plan's Material font sizes and generates
`WindowFont.kt` as in the upstream build. Rebuild the native library
with the flags shown above before running this version. The JNI font
argument is an array and Apple Navigation requires `exact_hrefs`.
For Apple Vectors and Frame, `exact-android-tool bake-vectors`
creates the same catalogue as the upstream APK builder. Set
`EXACT_ANDROID_TOOL` if the binary is outside the Contract compiler folder.
Use `EXACT_CORE_LINK` to override the path to `exact-core-link`.
Only the reference needs Rust and these tools.

Process Identity runs the original TypeScript worker and the generated
Kotlin diagnostics module. The two activities share a single Robolectric
sandbox. The C23 activity gets the same real module response through its
local provider. This compares the entire UUID without changing the text,
masking pixels or fixing the random seed. Each renderer shows the pending
and completed states on opening and after a refresh. The separate C23
widget test checks the default provider, including the version 4 UUID
and its stability across two refreshes.

Frame and Stocktake use the original Kotlin native views under the Rust
canvas. The host keeps the canvas on a separate layer so clearing its
preview rectangle exposes the native content. Frame opens with permission
denied, shows the bundled landscape, turns on the grid and returns to an
earlier denial. Stocktake starts with empty storage and shows the original
QR label before and after typing `A.4` into the code field. The C23 test
decodes the 384 × 384 label as `LIME-42`. Both comparisons leave the
camera closed and check that no permission request occurred.

The full suite also compares Sentry Local after initialization. It runs
the original `app.ts` worker with the Android wall clock. A
[test provider](ReporterProvider.kt) checks the 45 deployment fields
and acknowledges only `local/reporter.initialize`. The Rust test checks
that both buttons start disabled and become enabled. The C23 test runs
with a socket factory that refuses connections. This checks the ready
screen without loading a reporting SDK, sending events or comparing
timestamps and event IDs. The [separate C23 tests](../tests/SentryFixture.java)
check the outgoing envelopes in memory.

Koma checks the opening page, a button press with the request pending
and the final 402 × 920 px, 160 DPI summary. Both hosts defer delivery
until the pending state has been drawn. The C23 test intercepts the copy
request and checks its window and bounds. The Rust test verifies the
`captureScreens` call and its empty argument list. Neither host reads a
device display. Shortcut and failure paths have separate C23 widget tests.

SDUI Demo opens Artifact preview from the original Contract. On the Rust
side the test verifies the initial feed request and leaves it pending.
The comparison starts once the preview replaces the feed. It covers the
wrapped links, the section below them, the level-three heading and the
closed sandbox with no WebView. The [dedicated Android host](../../../apps/sdui-demo/android/run-android.sh)
for remote screens and widgets still needs a separate comparison using
the same server replies.

Apple Images uses the original `assets/sample.png` and
[shared response data](../tests/PhotoData.java) for twelve rows.
Eleven photos share a URL. The twelfth request stays pending while the
gallery changes tint. The test then changes that request to the small
image, verifies cancellation and removes the gallery. All four captures
show the load event for the asset, the error message from HTTP 503,
a 40 × 20 image with intrinsic dimensions and the filled star.
The Rust reference uses Android's ImageStore and the real size and event
callbacks. Each host decodes the image bytes independently. The comparison
does not measure latency or exercise a live server.

Apple Navigation checks the initial screen, changes the navigation bar
mode twice, resets it and visits the detail screen twice. Each time,
system Back returns to the updated move counter. The Android canvas
keeps the authored header visible in all three modes. Both hosts check
the external link destination without opening a browser. The Rust host
reads the result of `pressOrExternalHref` and the C23 host verifies the
outgoing Android intent under Robolectric.

Each run saves fresh PNGs and tab-separated diagnostic files under
`c23/build/android-comparison.*`. It checks the initial screen of Hello and
thirteen states for Apple Tabs. While the response is
pending, the test opens a detail from the header, covers and uncovers it,
then returns to the empty list with system Back. After delivery it checks
the product list, details, Search, Saved, tab history, system Back, cover
and uncover. Notes checks the list error after a 503 response and the
loaded list after tapping Retry and delivering the original
`apps/notes/data/notes.json`. It then opens the first note and checks
the pending request, a second 503, another retry, the native title field
filled by `note-1.json` and the list after system Back.
The test opens note 2, edits its title to `Ideas, sorted`, verifies the
PATCH request, handles HTTP 500 and retries with the original saved note
and list responses. It checks the new title on the list, opens another
detail and verifies that system Back cancels the outstanding read.

Apple Alerts compares the initial screen and the results of Keep, Remove,
Cancel, closing the guarded dialog and closing the resized sheet. The test
checks the dialog titles and action results while driving the native
controls. It captures the app surface after the dialog has closed.

Product Tabs checks twelve states including the selected tab and filter,
sorting, loading, upload, promo visibility and both inline confirmation
actions. The circular progress indicator uses a 1,200 ms clock. Both hosts
prime the first draw, clear the bitmap and render at the start of the cycle
or at 300 ms for the upload. The comparison includes every pixel of the ring.
The original `/returns` link has no local route and is not followed.

Apple Appearance checks ten states including a transparent tap target,
pointer event overrides, button colors, partial opacity and two list scrolls.
At a 104 px offset the Android reference scrolls the title with the card for
both `sticky` and `static`. The comparison reports both scrolls to Rust and
checks that neither requires a scene update. It captures the top of the
first card and its action. Later rows and hover behavior are outside the
pixel totals.

Forma Starter checks the opening page and every counter update after
pressing the three text buttons and the add symbol. Its inherited Forma
dials use the native defaults.

Apple Text checks the opening page with clamped lines, explicit line heights,
letter spacing, underline, strike-through, opacity and a horizontal strip.
Apple Vectors checks the initial icons, a stroke change, disabling and
re-enabling an icon button, pressing it and updating an unrelated counter.
The C23 widget suite also checks icon colors in dark mode.

Apple Fields checks the initial form and the
two states reached by tapping Next twice. The name field changes its
padding and hint, the second hint changes from translucent red to blue
and back to the default tint, and the draft switches to search and back.

Apple List checks the native search input while page 1 is pending. The
test enters `blue`, waits for the debounce timer, verifies the GET and
supplies `search.json`. Closing search after a second edit cancels the
new timer. Both hosts then receive the first 40 records. The test scrolls to trigger
each of the three remaining requests and compares both the pending and
loaded states. After all 160 records have loaded it scrolls to the last
row and jumps back to the top. Both hosts receive the four original JSON
pages from `apps/apple-list/data`. The test sets scroll offsets directly
and checks the labels and IDs of mounted rows, including rows buffered
outside the viewport.

Studio checks the initial view and a board with one card. Both hosts
receive a 409 response to the selection request. The test compares the
failure message and the refreshed board after the card becomes live.
The test deselects the card, edits `note.ink` to `#ff6600`, checks the
POST body and compares the refusal and the successful retry.

Apple Gestures compares the initial screen, the three successive deletions
of rows A, B and C, and the drawer expanded to 124 px and collapsed to 64 px.
Both hosts receive the same sequence of Android touch events across the
first remaining row. The test advances the animation clock in 16 ms steps
before each capture.

Five more captures check the standalone swipe card. The test drags right
to commit at +110 px, reverses directly to −110 px, then drags back to
rest without incrementing the swipe count. It commits to the right again
and checks that changing tabs and returning clears the translation while
retaining the counter.

Five captures check the Reorder tab. Both hosts mount all 12 tasks,
including the seven below the fold. The test moves t1 before t4, drops
c1 into the empty Done list, moves c1 back before c2 and then taps Reset.
Both hosts receive the same drag coordinates and timestamps relative
to each press.

Eight more captures follow the return to Gestures. A short photo drag
settles at the origin, a longer one moves the card and a double tap resets
it. The Kotlin harness calls the Android host's release callback after
applying the scene updates, as ExactActivity does when the contract keeps
the same transform. A 400 ms hold followed by a drag increments both
counters. The test drags the drawer up and down, opens the sheet to
−220 px and taps Close Sheet.

The comparison fails on any differing RGBA pixel, label count or test ID
count in a state. Each host skips hidden navigation subtrees. The diagnostic
coordinates are in each host's coordinate system and are excluded from
the text and ID counts. Each `.fields` file records the input type, IME
options, keyboard visibility setting, autofill importance and autofill
hints of visible EditText views in traversal order. A mismatch fails the
test even if the screens look identical. The initial comparison exposed
differences in 23 states across Apple Fields, Apple List, Notes and Studio.
The two Stocktake states bring the number of captures with fields to 25.

The viewport is 402 by 920 at mdpi with light mode, font scale 1 and no
system insets. This checks the app content surface on a Linux JVM. A device
can differ in fonts, graphics drivers, density, system chrome and input.
The test sets input values on the native EditText views with the keyboard
closed. Pixels inside separate dialog windows,
keyboard interaction, IME composition and fling gestures are outside this
comparison. The C23 APK for each app is independent of the test code and
the Rust host.

## Files diagnostic

The original Files example passes `contract build --target android`.
The native Rust session then refuses the literal `href="#reader"` on
the drag link. The [native URL rule](../../../engine/core-plan/src/translate.rs)
rejects fragment-only links and the [upstream census](../../../engine/core-plan/tests/census.tsv)
records the same missing `value.prop.href` binding.

To isolate layout while that refusal remains, run the separate diagnostic
with the dependencies and libraries above.

```sh
EXACT_ANDROID_JNI="$PWD/target/debug/libexact_android.so" \
  bash c23/android/compare/run.sh --probe-files
```

The diagnostic first requires that specific failure on the original plan.
It then builds a temporary Rust input with `href=""` on that link. The
C23 build always uses the original file. Neither input in the checkout
is edited. C23 loads the in-memory directory through the Android document
picker. The Rust provider checks the folder and file requests and supplies
the same three entries and text. The opening, listing, selection and
preview states matched in all four comparisons. This does not test drag
navigation. The four states are excluded from the 143 comparisons above.

## Apps awaiting a visual comparison

Both [compiler checks](../../HOST_CHECKS.md) accept 25 of the 39 original
Android apps when the Rust TypeScript tools are installed. The other 14
fail both checks. C23 also runs its own [widget tests](../tests/README.md)
on all 39. A passing widget test says nothing about how many pixels match.

The following apps need more than the current capture setup. The table
lists the inputs or host features required for a meaningful comparison.

| App | What the two hosts need to exercise |
| --- | --- |
| Caltrain | Register the [timetable source](../../../apps/caltrain/data/src/lib.rs), start both clocks at the same time and mount the glass, map and stack surfaces on the home screen. |
| Files | The original Rust session must admit the fragment link. See the [separate diagnostic](#files-diagnostic). |
| Shop | Mount the item entry and item code modules, supply the same catalogue replies and images, and enable Tier 2 text. |
| Tier2 Text | Run the Rust shaper on Android. The [JNI installer](../../../android/hybrid/src/tier2_text.rs) and [shaping bridge](../../../text/android/src/lib.rs) are both conditional on the Android target. Robolectric here loads a Linux library. |
