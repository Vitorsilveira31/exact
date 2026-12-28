# Exact 3 coverage

The branch starts from expo/exact revision 99e8b898b2. There are 42
top-level app.contract files under apps/. ChronoBounce, Plant Life and
Vector Swarm front game surfaces and are outside this port. Nested test
fixtures are separate from these 39 apps.

**39 of 39** apps compile and construct a tree. The C tests exercise each
of these directly from its original Contract. The port still accepts a
subset of Exact 3. A successful build does not establish that a new
app's imports, providers or UI work on its target platform. See
[host checks](#top-level-compiler-comparison),
[nested Web entry points](#nested-web-entry-points) and
[language checks](#language-checks) for the broader tests. The
[standalone Web survey](#standalone-web-sources) explains the checks.
[Open the list of compiler differences](WEB_FIXTURES.md) for individual files.

**Visual comparisons with Rust.** Chromium matched all 138 pairs across
22 apps, including the original 84. The [Web test suite](#standalone-web-sources)
and the [engine survey](#engine-web-fixtures) together cover 347 standalone
files. Both compilers accepted the same 290 and refused the same 57.
All 290 first frames matched in Chromium. The engine survey also matched
22 frames after actions. The [host input survey](#host-inputs-on-the-web)
adds 34 isolated files. Across these three sets, the compilers agreed
on all 381 decisions and the 311 accepted files gave identical first frames.
The [native comparisons](#native-comparisons)
matched 192 standard GTK pairs, 16 Fieldbook and 20 Terminal frames. A separate
interaction test matched 172/172 frames by default and 172/172 with full redraw.
The nested [local Notebook](#local-notebook-on-linux) matched all 28
GTK frames with normal redraws. It is outside the top-level table.
On Android, 143 states from 21 apps matched in Robolectric.
Each result covers the views, inputs and rendering settings
listed below. See the [Linux limits](desktop/README.md#remaining-linux-comparisons) for untested states.

| Platform | Apps checked for behavior | Apps with matching states | Apps outside the comparison totals |
| --- | ---: | ---: | ---: |
| Web | 39 | 22 | 17 |
| Linux | 39 | 26 | 13 |
| Android (Robolectric) | 39 | 21 | 18 |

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

## Nested Web entry points

The [audit](tests/audit-web.mjs) found 63 additional `app.contract`
files below the top level. With `WASM_OPT=-O0`, **60 compiled and
initialized**. The other **three were refused by both C23 and Rust**
in separate Web builds. The C23 audit builds the HTML, instantiates
the Wasm module, calls `ex_init`, and checks `ex_ready` and the initial
node count. It supplies no network responses. These are startup checks,
separate from the 39 examples and the screenshot comparisons.

~~~sh
make -C c23 audit-web WASM_OPT=-O0
~~~

The audit prints the first build diagnostic for each failure. A new
build failure, an unexpected diagnostic for the three known refusals,
or any initialization failure makes the check fail. For the three
refusals we also ran `exact build web --release` in the original app
directories with fresh output paths. Diagnostics differ between engines.

| Entry point under apps/ | C23 | Rust |
| --- | --- | --- |
| `notes/fixtures/local` | Device collections require Linux | Refuses the origin collection |
| `notes/release` | No secret-bearing Authorization header support | Refuses the origin collection |
| `web-fixture/refusals` | Unresolved relaunch action | Four expected diagnostics in [the upstream test](../web/tests/collection.rs) |

**Published Web views.** Chromium matched **59 of 59** opening PNGs
for the nested apps that Rust could publish. The [comparison](tests/nested-frames.mjs)
copies each original directory without its build cache. It keeps the
sibling manifest if present and supplies a minimal identity otherwise.
Each pair uses a 390 × 810 light viewport with reduced motion. The
[shadow example](../apps/web-fixture/shadow/app.contract) also matched
after pressing the button and in both states in dark mode.

The four unavailable Rust references are the three entries above
and [Sheet Editor](../apps/apple-navigation/sheet-editor/app.contract).
Its C23 startup passes. Rust rejects `-exact-return-presses="default"`
in this standalone Web build. Its [C23 interactions](tests/controls.mjs)
remain separate from the visual results.

~~~sh
CHROMIUM_PATH=/usr/bin/chromium make -s -C c23 compare-nested-web \
  RUST_EXACT=/absolute/path/to/exact WASM_OPT=-O0
~~~

The [browser checks](tests/controls.mjs) cover form events and validation,
assets, switching tabs, route history, nested sheets, keyed row updates,
scroll position, delayed mounts and component styles. Additional scripts
check [paging](tests/reach.mjs), [source families](tests/members.mjs),
[localization](tests/languages.mjs) and [sorting, focus and scroll anchors
in 1,000 rows](tests/long-list.mjs). They use intercepted requests.
The Web permission adapter for `@exact/location` queries permission
state only. It does not ask for coordinates.

* [Expressions](tests/expr.mjs) matched all 636 text values from the
  official Chromium record. The order and the full-page PNG at 390 px
  also matched a fresh Rust build.
* [Static blog](tests/static-pages.mjs) published four HTML files from
  the original JSON and route declarations. All four matched Rust
  `--release` byte for byte, with zero scripts. This path supports
  flat scalar records from a sibling JSON file, one final path parameter,
  local links and a subset of Markdown.
* [Products](tests/snapshots.mjs) publishes five HTML documents and a
  route map identical to the original release, byte for byte. The test
  follows links and browser history with JavaScript disabled. Web
  snapshots support explicit sibling JSON files for GET resources
  on fixed build routes and declared query states. The static host
  must use `routes.json` to resolve query strings. A separate test runs
  the same Contract without its snapshot manifest against an intercepted GET.
* [POST tests](tests/http-post.c) cover the original `requests` app,
  resource and branches contracts. Checks include 15 requests with typed
  JSON bodies. The tests never send data to the example domain. The
  transport accepts static custom X- headers and retains its original
  origin restrictions.

To repeat the extra comparisons, pass each script the corresponding
Rust build. Run from `c23/` with the Web dependencies installed.

~~~sh
bun tests/expr.mjs /absolute/path/to/expr/index.html
bun tests/static-pages.mjs /absolute/path/to/static-blog
bun tests/snapshots.mjs /absolute/path/to/products
~~~

## Nested compiler comparison

The [target survey](tests/nested_targets.py) compares `exact check`,
C23 `--check` and C23 header generation on the same 63 nested
`app.contract` files.
It uses the original folder and supplies a temporary identity to both
compilers when the manifest is missing. Each row counts compiler
decisions only. A successful check alone says nothing about how the
page renders, whether a package works or whether a service responds.

**Host checks.** C23 `--check` agreed with Rust on all **189 decisions**.
Both accepted 59 and refused four on Web and on Android. Both accepted
54 and refused nine on Linux. These 63 entry points exclude the 39
top-level apps. Additional [host probes](tests/check_targets.py) check
return-key behavior, links, shadows, location permissions and HTTP
methods, addresses and headers. A check still cannot establish that an
arbitrary Contract, external module or TypeScript worker will run.

**Header generation.** C23 `--target` can generate code for eight more
target and Contract combinations. It accepted every entry point that
passed the Rust check on its target.

| Target | Both accept | Rust only | C23 only | Both refuse |
| --- | ---: | ---: | ---: | ---: |
| Web | 59 | 0 | 1 | 3 |
| Linux | 54 | 0 | 6 | 3 |
| Android | 59 | 0 | 1 | 3 |

Both compilers now accept [Notes with sign-in](#account-notes-on-linux)
on Linux. They both refuse this entry point on Web and Android. The
[local Notebook](#local-notebook-on-linux) runs without an account.

The generator accepts the standalone Sheet Editor on all three targets.
Its default Return button is outside the Rust host rules. On Linux
the generator also accepts five Web fixtures with a fragment link
(`long-list`), a location permission (`package-call`), request headers
(`reach`), a JSON read over POST (`requests`) and a shadow (`shadow`).
These differences need contract and host checks before counting any
of them as compatible. The Rust Linux check for `web-fixture/data`
requires the upstream TypeScript tools. A missing tool now stops the
survey. Set `EXACT_TS_TOOLS_DIR` if the tools are outside the default
cache. Repeat the survey from `c23` with
`python3 tests/nested_targets.py build/contract --rust "$RUST_EXACT"`.

The Android packaging check built and verified four signed ARM64
debug APKs with the SDK and NDK. It covered `web-fixture/expr`,
`web-fixture/nodes`, `web-fixture/wprops` and the original editor
Contract extracted from the Linux tests. Widget checks ran separately
in Robolectric on the host JVM.

### Top-level compiler comparison

All **117** host checks agreed for the 39 non-game apps. This brings
the combined total to **306 of 306** across 102 inputs on three hosts.
Both compilers accepted 243 cases and refused 63. C23 can also generate
headers in 54 of those refused cases. See [host checks](HOST_CHECKS.md)
for the worker restrictions and steps to repeat the comparison.

| Host | Both checks accept | Both checks refuse | C23 headers generated |
| --- | ---: | ---: | ---: |
| Web | 20 | 19 | 39 |
| Linux | 26 | 13 | 39 |
| Android | 25 | 14 | 39 |

### Account Notes on Linux

The original [release Contract](../apps/notes/release/app.contract)
and [manifest](../apps/notes/release/app.json) build without edits.
The [account checks](tests/account_manifest.py) agree with Rust on 54
manifest and source variants. Four additional checks record C23 limits.
The [model](tests/account-model.c) exercises the unchanged app and a
temporary view that renders the public sign-in and sign-out outcomes.

The [GTK test](tests/account-gtk.py) runs four launches against a local
test issuer. It checks cancellation, forwarding a callback from a
second process, ignoring unsolicited and duplicate callbacks, profile
verification, saving and reopening a note, offline startup, refreshing
after a 401 and switching between two accounts. The [AT-SPI test](tests/account-accessibility.py)
runs the original Linux trial's `drive` and `lock_account` functions,
including Back, Alt+Left and removal of private data from the accessibility
tree. The same trial passed again with the original
[Exact test issuer](../auth/test-idp/src/bin/exact-auth-idp.rs)
as a separate process. These checks use a private GNOME keyring. They substitute a test
browser and installation check. They measure behavior, without a paired
Rust image comparison.

The [OAuth tests](tests/gtk-account-oauth.py) cover 27 loopback scenarios
and seven rejected issuer configurations. The [store tests](tests/gtk-account-store.c)
exercise encrypted per-account snapshots, changed files, lost keys,
failed writes, real Secret Service round trips and locking.
The [Debian packaging test](tests/account-package.py) reproduced the
archive byte for byte and checked permissions, dependencies, launcher
and callback registration. With GCC 14.2 and `-Os`, the Linux executable
measured 292,800 bytes and the Debian package 125,358 bytes. These sizes
exclude installed system libraries and the test issuer. The packaging
test never installs a package or changes the
desktop defaults. See [setup and limits](desktop/README.md#account-notes).

### Local Notebook on Linux

The original [Notebook](../apps/notes/fixtures/local/app.contract) runs
on GTK. The [model checks](tests/native_origin.py) use it and a renamed
schema in ascending order. Both compilers rejected 19 invalid edits,
including nine consecutive writes and nine writes spread across calls.
Both accepted eight writes on each of two mutually exclusive paths.
The new key comes from `added.id` even if the stored field is called
`uid`. C23 checked 20 malformed snapshots, row and byte limits, late
acknowledgements, failed writes and recovery. A title can fit the input
field and overflow its derived button ID. The store binds every row
before accepting a write or opening a file, including rows whose index
grew from one digit to two after an insertion.

The [GTK test](tests/origin-gtk.c) passed at 1× and 2× across three
processes. It checks labels, the left edge of the clickable area, row
positions, key and widget identity after reordering, Unicode selection
after Done and a save immediately before closing. The production
executable also passed the upstream [desktop test](../host/linux/trials/gtk/desktop_test.py)
through AT-SPI and X11. Its temporary copy changes only the path used
to corrupt the snapshot. This exercises a second process competing for
the store and four launches of the same binary. The original test also
passed on Rust after disabling the outer GTK 4 window decoration in that
accessibility session. The two storage formats are independent. The
test does not migrate existing Rust data.

The [pixel comparison](desktop/README.md#local-notebook) matched **28/28**
full client images, or **21,278,700 RGB pixels**, with standard decorations,
normal redraws and no masks. The same pointer and keyboard sequence ran
in light and dark themes at 1× and 2×. It covers opening, adding Olive,
opening its row, saving Cedar, pressing Done, adding a long title with
a trailing space, and resizing to 390 × 810 or 1024 × 810 logical pixels.
The C23 host now restores the selected draft, draws an idle entry using
fractional font metrics and centers a collapsed caption within the
original hit area. The saved value retains its spaces. The comparison
waits for transient outlines to disappear. It does not measure animation
timings, cursor blinking or input method composition.
See the [published files and build stages](COLD_BUILD.md#local-notebook-on-linux).

The [corpus checks](tests/origin_corpus.py) and
[GTK tests](tests/origin-rows-gtk.c) exercise the original
`origin-collection` and `origin-collection-set` examples with a temporary
app identity. Each replaces or edits a title, removes a record, edits the
row that moved, deletes the last row and reopens the empty collection.
The [Books checks](tests/origin_books.py) use the original collection in
[the data guide](../docs/site/pages/data.md) and two extra actions in a
temporary copy. An add can supply a key to the next write. A failed
third write leaves all stored rows unchanged. Rust checked both sources.
The [GTK test](tests/origin-books-gtk.c) checks the original Rename
button when typing a replacement title, clearing the field or entering
only spaces. It also marks a book as read, renames it and removes both
records. Unchanged rows keep their buttons as the draft changes.

The [key tests](tests/origin_keys.py) replayed 36 operations in both C23
and `exact test --target linux`. They cover caller-supplied keys including
empty and Unicode values, partial updates, absent keys and reloads.
The largest accepted UTF-8 keys in these cases were 993 bytes for a
numeric order, 996 for a three-byte title and 499 for key order. Adding
one byte failed in each case. To run the cross-check, set `RUST_EXACT`
to the absolute path of the Rust CLI when running `make -C c23 test-compiler`.

### Image sources on Android

The [model checks](tests/android-images.c) and
[Robolectric tests](android/tests/ImageSourcesFixture.java) exercise
the original `web-fixture/nodes` and `web-fixture/wprops`. Android
retains image addresses from root-relative strings, state and product
records, including replacement URLs after refresh. The tests inspect
the layout size, accessible text and absence of an unexpected socket
or bundled asset. The two data responses come from a mock connection.

These fixtures use paths like `/image.svg`. Android has no site origin
for resolving them. The [Rust host](../android/hybrid/app/src/main/java/exact/android/images/ImageStore.kt)
and [C23 host](android/Images.java) leave the image area empty. C23
does not open such paths from disk or infer an origin from a request.
Only explicit literal `assets/` references can package local files.
The test covers unresolved addresses, with no pixel comparison.

### Native expression rows

The original [expression fixture](../apps/web-fixture/expr/app.contract)
uses one reusable row template for a column of nested text on Web,
Linux and Android. The [model test](tests/native_fragments.py) binds
the native rows in both directions, reverses the input, checks an empty
response and rejects a stale reply. The [GTK test](tests/expr-gtk.c)
under Xvfb at scales 1 and 2 and the [Android test](android/tests/ExprFixture.java)
in Robolectric each mounted all 636 text labels in order, including
empty text. Every ID and value matched the upstream
[Chromium record](../web/tests/expr-chrome.json) after a repeated update.
GTK also checked that the labels occupied separate lines. Only the Web
test compared the full screenshot with Rust. All three tests use
`rows.json` from the app without contacting the example server.

Run `make test-linux-expr` with a display and
`bash android/tests/widgets.sh web-fixture/expr` with the Android test
dependencies. The model checks run as part of `make test-compiler`.

### Native input and scrolling

The original [events fixture](../apps/web-fixture/events/app.contract)
runs in [GTK](tests/input-events-gtk.c) under Xvfb at scales 1 and 2
and in [Android](android/tests/EventsFixture.java) under Robolectric.
The tests cover editing, committing on blur, changing focus, and both
scroll axes. GTK checks Enter, Escape and Tab through three listeners.
Android text fields leave those listeners silent, consistent with the
Rust target warnings. GTK runs without the HTTP adapter. The Android
test returns a simulated list response.

The [focus tests](tests/focus_route.py) extract two contracts and their
expected logs from [the Linux host suite](../host/linux/tests/desktop/editor.rs).
Both native C models reproduced the direct and bubbling order, skipped
a retired listener and matched all nine moves between fields, buttons
and the outside of a group. The [model checks](tests/input-events.c)
also reject an invalid key payload, nonfinite offsets and scrolling
on an unrelated field.

The [editor tests](tests/native_editor.py) reuse the first Contract
from that same Linux suite. Both native models report live edits through
`input` and one `change` for an altered value before `blur`. The tests
reverse the listener order, omit focus listeners and use a multiline
variant with explicit submit. Returning to the initial value suppresses
`change`. After Enter, the next edit starts from the last confirmed value.

[GTK](tests/editor-gtk.c) also checks that a delayed blur from an earlier
session cannot dismiss a newly focused editor. The GTK test includes
the platform effects adapter used by normal builds. The
[Android test](android/tests/EditorFixture.java) covers repeated keyboard
confirmation and a second variant where Enter adds a newline in a
`textarea` without a submit handler. Neither host duplicates `change`
on a subsequent blur. These comparisons check event order and displayed
state against expected values in the source tests. Full IME composition,
physical devices and pixel comparisons of the editor remain unverified.

~~~sh
xvfb-run -a make -C c23 test-linux-events test-linux-editor
make -C c23 test-android APPS="apple-fields notes apple-list"
~~~

## Other example entry points

Some examples have more than one root in a directory. The
[additional comparison](tests/extra-roots.mjs) found 12 files with a
top-level `component App` or `component Root` outside the files named
`app.contract`. Each runs in isolation with the same minimal manifest.
Both compilers refused [Apple Fields focus](../apps/apple-fields/focus.contract).
Rust reported `web.static-required`. C23 reported an unresolved
`setSelectionRange` action. The other **11 of 11** produced the same
initial PNGs in Chromium with `WASM_OPT=-Oz`. In total, **28 of 28**
images matched, including six changes to
[the scalar counter](../apps/web-fixture/expr/scalars.contract) at and around
the 500-character limit and 11 readings of
[element languages](../apps/web-fixture/expr/languages.contract).
The Web check distinguishes a scripted button click outside an open
modal from physical input, which the browser blocks. These tests share
some files with the individual checks below. Their totals overlap.

* [Draft](tests/draft-record.mjs) matched five PNGs, including edits
  through a child component, flipping the card and editing the reverse.
  Three more matched the upstream numeric binding case. Division by
  zero preserved the previous amount and halving it still worked.
  Binding supports direct scalar fields of a writable record. Nested
  paths and computed fields are outside this implementation.
* [Unicode edits](tests/unicode.mjs) matched five PNGs for the original
  [hint](../apps/web-fixture/expr/graphemes.contract) and 40 for an
  extension of the same input. The extension exercises three hint
  lengths and 13 edits from the upstream [expression tests](../web/src/expr_tests/grapheme_tests.rs).
  The test compares nine displayed values per edit, including grapheme
  positions in UTF-16 units, ideographs, accent folding and all four
  normalization forms. Materialized grapheme lists have a 256-row
  limit. Prefixes and scalar counts scan the string directly.
* [Language tags](tests/canonical-locale.c) matched all 63 entries in
  the [Rust corpus](../engine/stdlib/src/language_tags.tsv). The C parser
  preserves obsolete language codes. Browser validation of malformed
  extensions can differ from Rust. For example, Node 24 accepted
  `en-u-ca-foo-ca-i0`, which C23 and the Rust engine rejected.
  Element language tests cover a missing target, an empty override,
  hidden content and dialogs. Nested inactive branches inside hidden
  content and repeated IDs still need separate checks.

[Native model tests](tests/string_ops.py) run the same expressions
with Web, Linux and Android headers. The [grapheme test](tests/grapheme.c)
passed 853 Unicode 18 break cases using the project's pinned data.
The [normalization test](tests/normalize.c) passed 20,034 Unicode 17
rows, each with five input columns and four forms, plus single scalar
checks. C strings reserve U+0000 for termination. Regular tests use
the small checked-in samples. To repeat the larger suites, supply the
UCD files for the corresponding versions.

~~~sh
make -C c23 test-compiler EXACT_UCD_DIR=/path/to/grapheme-data \
  NORMALIZATION_TEST=/path/to/NormalizationTest.txt
~~~

The [grapheme](grapheme-data.py), [accent](accent-data.mjs) and
[normalization](normalize-data.mjs) generators run only when updating
the checked-in tables. Each app includes only the table groups requested
by its expressions. Regeneration uses Python for the repository's
grapheme data and Node with Unicode 17 for the other tables.

## Language checks

The [ID and number tests](tests/string_ops.py) check `Id<T>`,
`Id<T, string>` and `Id<T, number>`, including numeric fields in local
records and optional projections. A required numeric ID starts at zero.
The tests also check numeric GET replies, a JSON POST with an unquoted ID,
rejection of a nonfinite value and a numeric mutation reply. C23 keeps
canonical text internally. The [saved ID checks](tests/id_storage.c)
verify both directions of the JSON conversion for numbers, padded strings,
optional values, nested records and lists of records. They also exercise a
selection with an `InputEvent` in each generated model.

The [ID and route type checks](tests/id_types.py) start from the upstream
function, conditional, route and select cases and the original Notes source.
The Rust CLI accepted 145 and refused 314 of the 459 inputs. All three
C23 targets made the same decisions. The checks distinguish entities, carriers and plain
values in comparisons, function calls, actions, optionals, record fields,
selects, requests and responses. They compare acceptance and rejection,
without requiring identical diagnostic text. Recheck with
`python3 tests/id_types.py build/contract --rust "$RUST_EXACT"` from
`c23`. In five cases from [LLP 1259](../contract/cli/tests/it/llp1259.rs)
the first argument supplied by a view gives an untyped action and an
optional state their types. Explicit annotations produced identical C
in all 15 comparisons. The inference pass covers direct calls, row
variables and select values in these examples.

The [list checks](tests/id_lists.py) add 384 cases derived from the
upstream functions, deck declarations and the Android module's
`Moved.rest` field. Rust accepted 182 and refused 202. All three C23
targets agreed on all 384 decisions, and Clang checked 364 generated
models after deduplicating identical headers within each case.
Run the full comparison from `c23` with
`python3 -B tests/id_lists.py build/contract --rust "$RUST_EXACT" --syntax`.
The default tests use the recorded decisions and do not invoke Rust.

- `Id<Item>[]` and `Id<Item, number>[]` preserve their entity through
  calls, optional values, keyed rows, filters, sorting and indexing.
  Combining both carriers with `append`, `prepend` or `concat` produces
  text IDs. `toggle`, `includes` and `indexOf` require the same carrier.
- Simple writes can determine the element type of an initial `[]` even
  when a derive reads the list before the action. More complex writes
  still depend on declaration order. Explicit element types avoid that
  dependency. The ordinary C23 list limit is 16 elements. Larger ID
  lists and arbitrary nested ID arrays remain outside this check.
- The [storage tests](tests/id_list_storage.c) check 9 valid and 13
  invalid restores, including optional lists and fields inside records.
  The [action test](tests/id_list_storage.py) checks displayed text and
  indexed state before and after editing. It checks mixed-carrier
  `append` inline. Rust accepts the corresponding separate derive at
  compile time but refused that version at startup.
- The [Chromium comparison](tests/id-list-web.mjs) matched 15 of 15
  paired screenshots at 390 × 810. Twelve exercise keyed rows and
  local storage, including `"007"`, `"7"`, numeric values, reload and a
  mixed array rejected as a unit. Three cover [simulated HTTP
  requests](tests/id-list-requests.contract) before and after reads
  and a save. Both hosts sent numeric IDs as numbers and retained
  the string `"042"`. These fixtures are separate from the app counts.

The [numeric label checks](tests/scalar_text.py) use the scalar text
case from LLP 1259. All three targets display numeric text, headings
and button titles before and after a tap. Raw IDs require `formatId`.
A boolean or list in the same text position is rejected.

The [route checks](tests/id_routes.py) perform 17 visits on each target
model. They check padded text IDs, signed and unsigned safe integers,
percent decoding, enum and boolean parameters, and the retained screen
after a rejected visit. They include the original
[leading zeroes example](../contract/cli/tests/it/route_params.rs).
The [Chromium comparison](tests/id-navigation.mjs) adds the navigation
handler from [tab-outlet](../web/tests/routes/tab-outlet.contract) so the
Rust static publisher can open those URLs. Nine pairs matched exactly.
They show `001/007`, links with signed and unsigned defaults, and the
original Picker before and after choosing Travel. The two cases with
inferred types also compare the initial page and the menu revealed by
pressing Go. These nine pairs are outside the app totals.
An unmatched ID in a controlled select now leaves the field blank until
the user picks a value. The Web publisher includes the control runtime
even when that select is the only interactive element on the page.

`formatDecimal` accepts up to 20 places. `toFixed` and `formatNumber`
accept up to 100.

[Component defaults](tests/prop-defaults.contract) cover inline parameters
and `props` blocks, including explicit false and zero, a function call,
an optional value, a no-op action and a supplied callback. The
[list method checks](tests/list_methods.py) run the same actions and
assertions with C23 and, when configured, the Rust CLI. They cover
`append`, bounded `prepend`, `toggle`, `some`, `every`, `find`,
`isSome` and `isNone` on scalar collections and their results.

Of 294 programs with inline tests under `semantics/corpus`, 257 have
at least one inline assertion. The [corpus selection](tests/corpus.py)
passes **610 original tests with 1,671 assertions in 256 of those 257
programs**. The remaining program has the same three failed expectations
in both engines. Sidecar files and scripts without assertions are excluded
from that denominator.

| Execution | Programs | Tests | Assertions |
| --- | ---: | ---: | ---: |
| Entire file checked in C23 and the Rust CLI | 146 | 433 | 1,223 |
| Other C23 inline files | 54 | 105 | 243 |
| C23 with generated test data | 56 | 72 | 205 |

The Rust CLI also ran 26 selected tests with 80 assertions in 18 files
from the last two groups. The selection uses original test names and
fresh sessions, so a rejected step in a different test cannot interrupt
the comparison. Across the three groups, **164 files, 459 tests and
1,303 assertions passed in both engines**. The table counts each test
once. The mode test uses its original design file. Two clipboard tests
declare the write permission in the temporary manifest and inspect the
commands without accessing a system clipboard.

A further 37 programs contain 39 scripts with no authored assertions.
The suite executes all of them, covering all 294 inline programs. It
does not infer equivalence from the absence of a crash.

The [property runner](tests/properties.py) checks all eight separate
`.test.contract` files in [properties](../semantics/corpus/properties)
outside the inline totals. `make -C c23 test-corpus` runs both suites.

| Property files | Observed result |
| --- | --- |
| `holds`, `stays` | Two original scripts pass. The C runner checks 14 state and action properties across their inputs. |
| `false`, `stays-false` | Two supplemental taps expose the intended counterexample in each file. |
| `cone-clock`, `cone-resource` | The compiler refuses observations that depend on time or a resource. The diagnostic names the intermediate function or derives. |
| `never-then` | The tap succeeds. The failed continuation is attributed to `bad`. |
| `clock-until` | Two of three scripts pass with generated test data. In the second, the wait at line 12 ends the script with an unmet condition. |

The [synchronous wait](../semantics/difftest/src/settle.rs) processes a
pending reply without advancing a timer. A separate test exercises the
timer and reload steps after the unmet wait. The plain Rust CLI lacks
the `save` provider and also fails the first script in `clock-until`.
Its `test` command checks the script steps in `holds` and `stays`.
The additional property evaluations follow the
[differential runner](../semantics/difftest/src/property.rs).
The C runner supports `after` for synchronous inputs only.

The [pure assertion check](tests/asserts.py) separately evaluates the
five original top-level assertions in Caltrain and the seven imported
from Shop's helpers. The test also checks an intentionally false
predicate, its source location and the unchanged release header.

The Rust CLI stops at a refused initialization or event, and its text
queries omit SVG tspan content. Some timers require host scheduling
that the CLI does not provide. The second group includes these cases.
For example the C23 date and time inputs follow the authored HTML
expectations for seconds and the space separator in `datetime-local`.
The Rust CLI refuses some of those inputs. Passing these cases in C23
does not show identical dispatch behavior in both runners.

The third group uses `--test-oracle` and `EX_TEST`. It follows the
upstream differential runner's seeded generator for resource reads,
mutations, continuations and queues. The seed includes the original
fixture path and test name. Ordinary app builds still require a provider.
The [source value checks](tests/oracle.c) also check 74 visible values
across thirteen programs, including duplicate row keys and forwarded input.
Seven of those programs have no original assertions and are outside the
table. These checks do not run the full Rust and Lean differential suite.

Two original row deletion programs pass in both engines. A third,
`views/delete-row-contexts`, expects three buttons to be absent.
Both engines generate them. The runner checks the original failure at
lines 157, 158 and 163 in C23. With `RUST_EXACT` it also verifies all
three diagnostics from the original script in the Rust CLI. A separate [card test](tests/delete-cards.test.contract)
checks those IDs and their actions against the current Rust behavior.
It is excluded from the counts above.

[Route text](tests/location-values.mjs) tests cover mixed-case names,
long paths, malformed UTF-8 and decoded zero bytes. Direct text bindings
retain embedded zeroes through `ex_text_length`, the Web renderer and
[Android JNI](android/tests/LocationText.java). Operations requiring a
terminated C string still reject this input. The GTK label API does
not preserve embedded zeroes.

The [command tests](tests/commands.c) check issue order and rollback.
[Scroll tests](tests/scroll-into-view.mjs) check ordered dispatch to
elements and keyed rows on Web. A virtual list can locate an unmounted
row by evaluating its key against the current data. Numeric, boolean
and string keys are distinct, including `0` and `"0"`. The C23 Web
host also accepts an explicit outer row, which the Rust Web publisher
refused in this check.
[Timed commands](tests/timed-commands.mjs) check argument encoding and
cancellation without an audio or MIDI device. Passing them does not
establish playback, hardware delivery or timing on a real device.

The checks include all 17 programs in `numbers/`, with sine and cosine,
deterministic draws and nonfinite state. Other cases cover action
ordering, expressions, UTF-16 strings, binary64 arithmetic, decimal
formatting, list construction, structural record and option equality,
component state, persistence and view updates. Formatting covers fixed
numeric UTC offsets, translated messages and the tested number, date
and time patterns from the upstream CLDR tables. Set `EXACT_CLDR_FILE`
when building localized formats outside the checkout. Arbitrary locales
and structured message selectors remain outside this coverage. For
[Web wall time](tests/clock-integrations.mjs), C23 checks literal and
dynamic zone names against the 598 names in `tzdb_data` 0.2.7 and uses
the browser for offsets. The [name table](zone-names.h) must be kept in
sync with the Rust lockfile. The generic stable sort handles up to 64 elements. A projected
Web resource list supports up to 1,024 sorted rows. The text checks cover
UTF-16 positions and substitutions, plus Unicode 17 default case
conversions including final sigma and uppercase expansions. The [mapping generator](lowercase-data.mjs)
is only needed to update the checked-in tables. Materialized
ranges default to 16 rows. Apps with an explicit numeric list capacity
can request up to 1,024. Direct range templates can represent up to
65,536 rows. Large record literals support up to 256 entries.
Run both engines from the repository root with

~~~sh
make -C c23 test-corpus RUST_EXACT=/absolute/path/to/exact
~~~

The virtual clock runs 33 timer programs. Of these, 32 include
assertions. The input budget script has no assertions of its own.
The suite checks gated
and keyed tasks, frame deadlines, fractional advances and refused actions.
Wait and tolerance options are limited to virtual time. The C23 publisher
rejects them in real builds, as the Rust Web publisher does. The separate
[browser checks](tests/timers.mjs) use published original contracts to
test elapsed time at a button press, cancellation and rearming of animation
frames, and a deadline that still fires while frames are withheld.

## Standalone compiler fixtures

The upstream `contract/corpus` is separate from both the example apps
and the inline semantics suite. It includes helper files with no app
root, tests that expect a refused boot, and apps requiring test services.
The checks treat each `.contract` file as a standalone Web app.
The publication tests also initialize each generated Wasm module,
reporting failed builds separately from failed initializations.

~~~sh
make -C c23 check-contract-web RUST_EXACT=/absolute/path/to/exact
make -C c23 audit-contract-web WASM_OPT=-O0
make -C c23 audit-contract-web WASM_OPT=-O0 RUST_EXACT=/absolute/path/to/exact
~~~

The first command compares the two Web checkers. Both reached the same
decision for **65 of 65** files, accepting 35 and refusing 30.
The other two commands measure C23 publication and initialization.
The third command also runs the original `exact check web` on a copy
of each file named `app.contract` with just an app name, an identifier
and the relative import where required. No `.ts` handlers, test responses
or custom renderers are supplied. C23 published **all 35 roots accepted
by the Rust check**. One of those is a deliberate boot refusal.

| Rust check and experimental C23 publication | Count |
| --- | ---: |
| Accepted by Rust, C23 emitted HTML and initialized a Wasm tree | 34 |
| Accepted by Rust, C23 emitted HTML and correctly stopped with `CallLimit` | 1 |
| Refused by Rust, C23 emitted HTML and initialized a Wasm tree | 5 |
| Refused by both | 25 |
| Accepted by Rust, C23 failed to publish | 0 |

The [Chromium comparison](tests/contract-pixels.mjs) matched **34 of 34**
initial PNGs for the files that Rust accepted and C23 could initialize.
The test builds both documents from the original file, freezes the clock
before loading either one, and blocks external requests. It compares
the entire 390 × 810 light viewport with reduced motion. It checks
`CallLimit` separately and excludes the five extra C23 builds. These
34 pictures are separate from the 138 app comparisons.

~~~sh
CHROMIUM_PATH=/usr/bin/chromium make -C c23 compare-contract-web \
  WASM_OPT=-O0 RUST_EXACT=/absolute/path/to/exact
~~~

Both checkers refuse the five extra builds available through `--target web`.
`grouped-touch` needs portable symbols and `inline-image` asks for
unbundled `app:/` images and inline alignment. The Rust checker also
refuses a dynamic not-found route in `lazy-derive`, a swipe handler in
`precedence` and shared element motion in `shared-elements`.

The two publishers do not necessarily give the same error for the 25
refusals. The Rust diagnostics fall into these groups.

| Missing requirement for publishing the standalone file | Files |
| --- | --- |
| Data provider or action implementation | `document`, `empty-list`, `instance`, `instance-args`, `list-construction`, `lists`, `now-screen`, `placeholder`, `records`, `routes`, `search`, `use/app` |
| Drawing surface and host | `canvas`, `surface`, `surface-empty`, `surface-named`, `surface-short` |
| Host capabilities or extra configuration | `browser-shell`, `delivery`, `file-pickers`, `iframe`, `share` |
| Origin collection support | `origin-collection`, `origin-collection-set` |
| A root component without required props | `use/row` is an imported component |

The next checks exercise behavior beyond the decision to publish.

* [Browser checks](tests/contract-views.mjs) passed on 18 files in
  `contract/corpus`. The separate [Web suite](#standalone-web-sources)
  includes the original route fixture
  [history-commits-split](../web/tests/routes/history-commits-split.contract).
  These checks exercise
  conditional styles and dimensions, nested scroll offsets, responsive
  widths, accessibility, keyboard focus, inline image layout, stacking,
  popovers, dialogs, per-tab navigation history, action geometry, viewport
  segments and CSS animation timing. [Focus changes](tests/focus-bubble.mjs)
  replay 11 original steps plus three extra checks against Rust's event log.
  The browser assertions are independent of screenshot comparisons.
  The inline image test verifies attributes and layout,
  without loading the unbundled `app:/` images.
* The 18 cases include `spring` and `transition`. The resting
  [spring converter](web/springs.js) matched 49,561 CSS samples across
  72 sets of coefficients at six decimal places. The comparison used
  the original [Web solver](../web/src/height-drag-spring.js) and the
  sampling rule in [height_drag.rs](../web/src/height_drag.rs). It
  measured numeric curves in JavaScript. Velocity after interrupting
  a running spring remains unverified.
* In Chromium, `accessibility` and `insets` check initial keyboard focus,
  inline link focusability, list semantics, light and dark [role colours](web/roles.mjs)
  and focus retention during pointer input. The Web route test checks
  that an unnumbered heading defaults to level two before and after navigation.
* The [form tests](tests/fieldsets.mjs) exercise disabled buttons,
  the first legend exemption, nested groups, keyboard submission,
  default selections and typed checkbox edits. The [select tests](tests/selects.mjs)
  cover grouped choices, headings and two-line content. Run
  `make -C c23 compare-web-controls` with the same `RUST_EXACT` and
  `CHROMIUM_PATH` settings as above to compare the Web fixtures' initial
  PNGs and run their browser assertions. These are separate from the 138 app pairs.
* [Range tests](tests/derive_limits.py) check the boundary at 65,535
  and 65,536 items, guarded reads and shared budgets for repeated reads
  within one text binding. C23 reports `CallLimit` without the Rust VM's
  program counter. This covers component range projections in text.
* [Empty lists](tests/empty_list.c) use the upstream runner's injected
  Tick data source. A real app still needs a provider.
* [Both forms](tests/derive.c) exercise 19 sections and 152 records.
  The test checks the visible labels after each of 100 edits per form.
* [Selection counts](tests/selection.c) cover a 256-item page with empty,
  complete and partial selections. [Record edits](tests/records.c) use
  the test runner's echo function. That test double is absent from
  published apps.
* [Surface arguments](tests/surface-names.c) check the additional
  `semantics/corpus/components/view-surface-names.contract` file, which
  has no inline test. It uses the same identifier for a renderer,
  local state and row and match bindings. The headless host observes
  the arguments without drawing a custom surface.

## Engine Web fixtures

The [engine survey](tests/engine-frames.mjs) treats all 93 original
`.contract` files under [engine](../engine) as separate inputs. Each gets
the same minimal manifest and file name. The comparison checks acceptance
with the upstream Rust CLI and the C23 compiler. In Chromium it compares
the entire PNG at 390 × 810 with reduced motion and a fixed clock at startup.

| Outcome | Files |
| --- | ---: |
| Both accepted, built and produced identical first frames | 67 |
| Both refused | 26 |
| Rust refused and C23 generated a header | 0 |
| Rust accepted and C23 refused | 0 |

The compilers agree on all 93 acceptance decisions. The nine corrected
refusals cover three unnamed dialogs under `api/tests/completions`,
`line-clamp`, the `link` and `panel` product fixtures, `display-toggle`,
`length-alias` without its design file and `live-font`. A separate check
restores the original `app.forma` for `length-alias`. Both engines render
the same PNG, and the C23 style test checks the resolved 12 px radius.
The survey does not check diagnostic wording or every valid combination
of features in an arbitrary app.

Another **17 pairs** match after interacting with eight fixtures.
They cover four scoped hint targets, a nested scroll, grid placement,
changing a keyed diary, optional section footers, disabled and destructive
buttons, display changes and repeated evaluation of the expression suite.
The grid and scroll tests also assert coordinates so a missing move
cannot pass just because the boxes have no color.
The [declared source test](tests/declared-source.mjs) adds **five** more
pairs after actions. Its opening frame already appears among the 67.
It covers concurrent GraphQL writes, partial data with errors, replies
out of order and recovery. The limit is 64 active parallel sends per
mutation. The original [native list callbacks](tests/native_lists.py)
also run with empty and populated slots.

The [timeout test](tests/source-timeouts.mjs) replays the 15 original
[request scenarios](../engine/core-engine/tests/timeouts/cases.json)
plus the two `with` cases on a routed page. Each runs before the headers
arrive and again with a body stream open, for **34 passes on each engine**.
The test replaces fetch, keeps the original HTTPS addresses and uses
Playwright's clock. It covers queued and parallel sends, timeouts,
unlimited uploads, late replies, suspension, live retries and pagination.
The C23 implementation supports a final scalar GET context outside the
address and headers. Pagination supports GET with one string parameter,
an optional string field for the next cursor and up to 32 total request
slots. Computed cursors, paginated POSTs, `failureMore` and server-held
conditional live reads remain outside this coverage.

The [math test](tests/real-math.mjs) checks six functions against the
upstream Web kernels over 51,936 binary64 results, including signed zero.
The [time tests](tests/elapsed.mjs) check 99 WebAssembly outputs, including
skipped and repeated local times, and reject three invalid calls.
Native C23 and WebAssembly also matched 11,116 rows in 30 locales,
including pt-BR, from the upstream [locale data](../engine/core-eval/tests/format_locales.json).
These cover 7,786 number formats, 2,340 durations and 990 relative times.
Some rows repeat the same number and options. The compiler includes
the corresponding CLDR fields only when a Contract uses those functions.

~~~sh
export RUST_EXACT=/absolute/path/to/exact CHROMIUM_PATH=/usr/bin/chromium
make -s -C c23 compare-engine-web WASM_OPT=-O0
~~~

## Host inputs on the Web

The [host input test](tests/host-contracts.mjs) compiles the original
files under `host/linux` and `android` as Web inputs with a minimal
manifest. The 34 files exclude six module declarations and a test
sidecar. Both compilers accepted 21 and rejected 13 in isolation.
This includes refusals for missing local packages and host-specific
properties. Restoring a package or using another host can change the outcome.

Chromium matched all **21 opening frames and 35 further frames**.
The assertions cover nested disclosures, draft retention, refused
toggles, keyboard activation, repeated popover anchors, virtual button
widths, scroll offsets, text sizing, scoped colors, guarded navigation,
split panes and separate input and change events. The hold-and-pan
sequence checks cancellation, clause index, travel and release speed.

The [multi-window test](tests/multi-window.mjs) also reads two Contracts
embedded in [the original publication test](../web/tests/multi_window_1212.rs).
It compares four additional frames and checks browser targets, link
relationships, opaque reuse keys and focus calls. Both tests intercept
`window.open` to check calls deterministically.

The [session test](tests/window-session.mjs) uses both
[sign-out examples](../web/tests/sign-out-windows-browser.test.mjs)
with one sender and two receiving pages in the same Chromium context.
Each engine acts as sender. The test compares the Rust and C23 receivers'
pixels, tabs, visit IDs and history after each reset. It checks an unrelated
app on the same origin, a second reset to the same URL and a held logout
POST. A refused history write leaves the old view in place and sends
no request. Each window waits for the POST before asking for a fresh session.
Opening the protected tab directly exercises startup focus and the
history change when sign-out selects a different tab.
All responses are local. This covers a single guarded route, a local
predicate or a static session GET, and no persistent response cache.
Multiple guards, kept replies, operating system window placement and
physical touch remain outside these comparisons.

~~~sh
export RUST_EXACT=/absolute/path/to/exact CHROMIUM_PATH=/usr/bin/chromium
make -s -C c23 compare-host-web WASM_OPT=-O0
~~~

## Standalone Web sources

**Compiler results agree on all 254 Web test sources.** Rust accepted
223 files and C23 generated a header for each one. Both compilers
refused the same 31 files. See the [diagnostics](WEB_FIXTURES.md) for
individual errors. The two compilers can report different reasons.

Each file runs alone as `app.contract`, with the same minimal `app.json`
for both compilers. Sibling imports, application assets and custom providers
are absent. Some files are fragments or deliberate refusal cases.

With its own design and SVGs, the [icon routes app](../web/tests/route-loading/icon-routes)
also passed both builds. [The browser test](tests/route-icons.mjs)
matched two PNGs, three routes and both 19-click sequences, including
presses before activation and switching between SVG and an image.
The C23 test delays WebAssembly initialization while the Rust test
delays the region download. These are separate from the 223 cases.

With the original [stream manifest](../web/tests/fixtures/live-replies/app.json),
[Live Replies](tests/live-replies.mjs) matched eight PNGs across startup,
formatted text, a bad event, a closed connection and a burst of 40 events
with and without a hovered control, split UTF-8 and invalid UTF-8.
Both builds receive real HTTP
responses on loopback. An earlier capture left the mouse over a moving
button and differed. The paired check now puts the pointer outside the
page or explicitly over Reconnect on both sides. The C23 test also checks
[six stream endings](tests/stream-end.mjs) from the original browser
suite, including a rejected action and refresh with no new message.
The test checks literal fallback for a single line over 16 KiB and
inert links. A page policy that blocks WebAssembly still prevents
the C23 application from starting. The Rust publication can fall back
to literal text when its separate Markdown reader is blocked.

The [stream list test](tests/stream-lists.c) covers a long row, copying,
slicing, overflow and recovery. Instead of allocating 64 KiB for each
row, Live Replies now shares that space across a whole list. A row can
use the entire remaining budget including its terminating byte. Ordinary
lists keep their original per-row sizes.

| Live Replies with `WASM_OPT=-Oz` | Initial Wasm memory | Wasm file | Standalone HTML |
| --- | ---: | ---: | ---: |
| Short rows, fails the long message | 1,376,256 B | 23,496 B | 70,469 B |
| Full response space per row | 10,158,080 B | 23,526 B | 70,908 B |
| Shared space per list | 2,293,760 B | 23,627 B | 71,044 B |

The initial memory column measures `exports.memory.buffer.byteLength`
directly after instantiation. It does not measure resident or peak memory.
All three runs used the same original Contract and the C23 generator.

With the three bundled MP4s, the [video part fixture](../web/tests/fixtures/video-part)
matched [seven decoded frames](tests/video-part-frames.mjs) byte for byte.
The [C23 publisher wrapper](tests/video-parts.mjs) ran the original
15 playback tests in Chromium. These exercise playback ranges, seeking,
file changes, visibility and autoplay. Run `make -s -C c23 test-web-video`
separately from other builds. The first case missed frames in one run
under load. All 15 passed on rerun with the same assertions.

**Startup.** A separate audit built HTML and unoptimized Wasm for all
**223** shared cases. All 223 modules instantiated and returned a ready,
nonempty tree after `ex_init`. This checks startup before the browser
delivers events, device readings or network replies.

**First frames.** All **223 of 223** files in the shared set matched
the Rust initial PNG in Chromium at 390 × 810, byte for byte. We checked
the file names against the startup audit. The two batches have no overlap.

| Coverage in this set | Matches |
| --- | ---: |
| [First frame plus C23 interaction tests](tests/contract-views.mjs) | 93/93 |
| [First frame only](tests/first-frames.mjs) | 130/130 |

The [capture harness](tests/contract-pixels.mjs) pauses the page clock,
uses reduced motion and holds external fetches pending. Some interactions
also have paired captures. The initial results do not establish that every
later state, data source, theme or screen size agrees. The 138 app
comparisons are separate. For the 200-row [mail workload](../web/tests/workloads/pressure.contract),
the [paired test](tests/range-views.mjs) also compares six later frames.
All seven PNGs matched, including the frame after clearing the filter.
The list now uses the Rust publisher's relative positioning. That fixed a
two-pixel difference at the corners of a button after the rows returned.

The [route reader](../web/tests/route-loading/read-routes/app.contract)
also matched after mouse, keyboard and checkbox input. The first click
adds a line above the button so its second click lands on the new text.
A second double-click on the stable layout delivered counts 1 and 2.
This checks the running page. It does not simulate delaying a Rust
region module during startup.

**Keyboard navigation.** The [widgets fixture](../web/tests/routes/widgets.contract)
uses a named argument in an action prop. The Web publisher includes the
upstream keyboard scripts for toolbars and grids using the kernel's role
definitions. The [browser adapter](tests/widget-keys.mjs) replays the
[14 original sequences](../web/tests/routes/widget-keys.mjs) in Chromium.
Both versions passed, including forward and reverse Tab order, arrow
keys in both writing directions, and focus recovery after removing a row.
The initial PNG also matched. This covers the document-level toolbar
and grid cases in that fixture. It excludes shadow roots and popover menus.

**The 20 previously missing sources.** Every case below passed a C23
browser test and matched the initial Rust screenshot. The rows describe
the interactions tested and the limits of that evidence.

| Cases | Coverage |
| --- | --- |
| [Five split layouts](tests/declared-splits.mjs) and [a second branch on one route](../web/tests/route-loading/stack-routes/app.contract) | Live width requests, draggable and keyboard separators, folded displays, visit IDs, route titles, scroll offsets and multiple branches. Both item branches render from one GET. The C23 document does not split those branches into separately fetched modules. |
| [Query list and long page](tests/query-window.mjs) | Filtered row anchors, redirection, scroll commands, Back, two Forward steps and retained visit IDs in the same document. The popover test exercises normal removal and reentry. Failure injected during DOM creation is outside that test. |
| [Guarded route](tests/guarded-turn.mjs) | A blur action resets the session, triggers a pending screen and revalidates one static GET. A refused history update restores the previous view. This path uses a single guard without tabs. |
| [Local package reads](tests/local-read.mjs) | All 16 PNGs matched with the original [Cards package](../web/tests/fixtures/local-read). The test opens a guarded route directly and via a link, allows and refuses the session, delivers three replies in reverse order and refreshes the latest search. Back and Forward restore the visit ID and focus on the link or Refresh button. |
| [Link atoms](tests/atom-press.mjs) | Markdown links deliver their payload on click, Space and Enter. The parser implements a subset of Markdown and excludes custom atom faces and editors. |
| [Clock and platform reads](tests/wall-clock.mjs) | Daylight saving transitions, language, color scheme, refresh, page lifetime, viewport-dependent requests and persisted currency. The clock screenshot fixes the random seed in both pages. Product reads use browser replies and do not test adoption of server-rendered purchase data. |
| [Contrast and tints](tests/badge.mjs) | The original content library renders the Badge, including custom contrast, optional values, clicks and an initial view without JavaScript. |
| [Shelves](tests/shelf-slots.mjs) and [Inbox](tests/inbox.mjs) | Reused list slots, retained keyboard focus, search, selection, archive and undo. The bounded command catalogue accepts up to 2,048 literal entries of at most 255 bytes each. |
| [Answers at startup](tests/opening-answers.mjs) | The original Web server helpers deliver eligible GET responses to client-rendered routes. The test uses a local directory server and a single HTML document. Publication manifests and requests with custom headers are outside this path. |
| [Visit replies](tests/reply-visits.mjs) | With 8, 64 and 512 keyed inputs, a covered draft keeps its DOM node and edited text as replies arrive. The new path retains the root and active visit. |
| [Request values](tests/request-values.mjs) | The extended test compares the JSON wire format, headers, URL and bindings for 12 numeric literals and an optional value. Run it with `EXACT_REQUEST_VALUES=1`. |
| [Conditional editor](tests/conditional-editor.mjs) | Reopening a component ignores stale writes. Clear cancels a pending write. The compiler accepts an HTTPS API with GET and POST sources. Local mutation queues and writes in repeated rows remain outside this support. |

**Browser checks.** The [range cases](tests/range-views.mjs) include
a 4,096-button board, 1,024 retained rows and rollback after a negative
extent. The nested board test checks four independent scrolling lists,
variable row heights and a skipped numeric key. Filtered numeric lists
can share a template with a bound of 256 values by default, up to 1,024
when the compiler infers a larger literal range. Stateful and
nested rows remain subject to the compiler's expansion limits.

The [logical spacing tests](README.md#logical-spacing) cover Web, Linux
and Android. They check the same six rectangles across two changes of
writing direction and reject conflicts with physical edges.
The [page background tests](tests/page-ground.mjs) cover the first
paint before activation, responsive color and scheme changes, and
conditional root layouts. The compiler checks literal alternatives in
direct layout conditionals. More complex expressions can require a
runtime check.

**Markdown.** The [static comparison](tests/markdown-corpus.mjs)
matched the visible text, block height, link labels, destinations,
targets and relationships of all **1,090** original [inputs](../web/tests/fixtures/markdown-inputs.json).
It renders up to 125 inputs per document at 390 pixels wide with
JavaScript disabled. All nine full-page PNG pairs were byte-identical.
This covers the Web text renderer. It does not establish parity for
native Markdown editors or interactive changes to arbitrary documents.

~~~sh
cd c23
RUST_EXACT=/absolute/path/to/exact CHROMIUM_PATH=/usr/bin/chromium \
  bun tests/markdown-corpus.mjs
~~~
[Query changes](tests/query-window.mjs) exercise visit identity, remounting,
fragment focus and scroll.

[Visit requests](tests/visit-requests.mjs) and [editable visits](tests/visit-inputs.mjs)
cover restoring completed GETs and scalar drafts on Back. Drafts live in
memory and are lost on page reload. Editing the active visit does not
yet refresh a covered visit's query. [Covered rows](tests/covered-rows.mjs)
exercise keyed drafts while a tab is hidden, with numeric JSON arrays at
8 and 64 entries. Larger or malformed arrays are rejected in this path.
[Scroll ownership](tests/scroll-ownership.mjs) covers a fixed-width split
and Back navigation. [Window visibility](tests/window-visibility.mjs)
checks scrolling and intersection events. The extra rows mounted outside
the viewport and intermediate scroll measurements can differ from Rust.

[GraphQL checks](tests/graphql.mjs) exercise 12 sets of intercepted responses
from [the Rust suite](../web/tests/sources-requests.rs). Each runs a read,
a write and a refresh, including partial data and failed writes.
[Storefront](tests/storefront.mjs) follows the original checkout flow.
[Motion](tests/view-motion.mjs) and [drag handles](tests/drag-handles.mjs)
cover reduced motion, pan, pinch and keyboard reordering.

[Page metadata](tests/document-head.mjs) covers title, description, canonical
link, image and robots, including nested overrides and restoration. Fixed
build routes publish their metadata and status codes. Interactive bodies
still need Wasm. [Geometry checks](tests/geometry.mjs) cover resize notifications and
measurements scoped to the initiating row. A [save dialog](tests/dialog-closure.mjs)
checks a cancelled dismissal, a failed POST, retry and replacement while
the close callback is pending. [Viewport tests](tests/viewport-segments.mjs)
check conditional readings across a resize and a delayed response.
[Conditional posture, density and segment counts](tests/viewport-gated.mjs)
matched two screenshots and nine changes of the display in Chromium,
with two conditions reading the same window independently. Width changes
at the threshold were separate from fold changes. Simultaneous events
can arrive in different orders.
[Text controls](tests/selection-popover.mjs) cover UTF-16 selections,
composition, blur, scroll completion and native popover state. The
[suggestion lists](tests/selects.mjs) use unique literal datalist IDs
in the same component. [Keyboard tests](tests/web-shortcuts.test.mjs)
run the upstream app shortcuts and explicit link cases.
Other checks cover [bound dialogs](tests/bound-dialogs.mjs),
[typed pointers](tests/pointer-rows.mjs), display density, hover, styles,
SVG filters and [wheel delivery](tests/wheel.mjs). A synthetic event
with the name `wheel` and no wheel fields is rejected by C23. The original
Rust page displayed invalid numbers for that malformed input.

Both compilers refuse the [visit resource](../web/tests/routes/visit-resource.contract)
with `web.credential-in-address`. The [C23 checks](tests/imports.py) trace
password and payment inputs into request and navigation addresses at
compile time, including change values and visible row keys.
[Private rows](tests/private-rows.mjs) also exercise allowed navigation
after a password edit and a scroll. These checks do not cover all data
flows through arbitrary actions or providers. Keep secrets out of URLs.

**Refusal checks.** [Compiler regressions](tests/imports.py) cover five files
that previously generated C23 headers despite a Rust refusal. The checks
cover [focus without a target](../web/tests/fixtures/active/active.contract)
through reachable Web handlers, [passive tabs with state](../web/tests/fixtures/covered-gates.contract),
[duplicate constant dialog targets](../web/tests/fixtures/dialog-conditional-copy.contract)
and [scalar reads after a write](../web/tests/fixtures/repeated-write-snapshot.contract)
in the same action block or a nested block. C23 stops at the first error.
It does not reproduce the full Rust analysis across actions or control paths.
The [commands test](tests/commands.mjs) verifies that Web rejects window
focus and runs the original command sequence in platform-neutral Wasm
with a local test adapter.

The [mode example](../web/tests/fixtures/mode-viewport/app.contract) depends
on a [sibling design](../web/tests/fixtures/mode-viewport/app.forma).
Both compilers refuse the isolated mode declarations. With that file present,
the initial Chromium PNG matched Rust. The C23 test also checks the gap
switching from 4 to 8 pixels and back across viewport changes. This extra
comparison is outside the 223 standalone matches.

Run from the repository root with Bun and a prebuilt original CLI.
The first command prints a Markdown table of every discrepancy with links
relative to this directory and the first diagnostic for each refusal.
The second runs the startup audit. It fails if either compiler alone
accepts a file or a shared case fails to build or initialize.

~~~sh
make -s -C c23 survey-web RUST_EXACT=/absolute/path/to/exact
make -s -C c23 audit-web-fixtures RUST_EXACT=/absolute/path/to/exact WASM_OPT=-O0
~~~

Run both comparison groups from the repository root. The first also
includes the mode example with its sibling design. The commands publish
new Rust references. The original Exact CLI is only a test dependency.

~~~sh
export RUST_EXACT=/absolute/path/to/exact CHROMIUM_PATH=/usr/bin/chromium
make -s -C c23 compare-web-controls WASM_OPT=-O0
make -s -C c23 compare-web-frames WASM_OPT=-O0
~~~

To rerun one comparison, use its path under `web/tests` without the
extension. Multiple paths are accepted. Each command can also print
the names in its group.

~~~sh
cd c23
bun tests/contract-views.mjs --list-controls
bun tests/first-frames.mjs --list
bun tests/contract-views.mjs --compare-controls routes/split-reader
bun tests/first-frames.mjs root-markup dimensions/pattern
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
Another 54 pairs matched across eight more apps, for a total of
**138 identical pairs across 22 apps**. The other 17 apps lack a
complete Web comparison. These results apply to the tested views
and browser configurations.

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

| Additional app | Identical PNG pairs |
| --- | ---: |
| apple-navigation | 8/8 |
| apple-text | 4/4 |
| apple-gestures | 6/6 |
| sentry | 6/6 |
| product-tabs | 4/4 |
| navigation-forms | 10/10 |
| surface-meter | 4/4 |
| sdui-demo | 12/12 |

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
  bun web/test.mjs apple-navigation apple-text apple-gestures sentry product-tabs navigation-forms
~~~

Apple Text checks line heights, fractional opacity, wrapping and snap
alignment. When both products fit, the second capture shows keyboard
focus on Next word.

For Product Tabs, add `"web_routes":{"external_exact":["/returns"]}`
to a copy of app.json for the Rust publisher. Chromium paints an
indeterminate progress bar outside the Web Animations API. The test
captures each version independently when its blue segment reaches the
left edge, then compares the full, unchanged PNGs.

Navigation Forms compares the initial list, validation errors, discard
confirmation, edited settings and the list after saving. Both versions
use the in-app Back button in the comparison. The standalone C23 test
uses browser Back. The Rust build did not show the discard dialog
after browser Back in this run.

Apple Gestures needs the upstream Web motion module. The test swipes the
card open and closed, pans and pinches the photo, opens the drawer and
reorders rows in one list and across columns. The comparison uses wheel
input for the browser scroller. The standalone C23 test also exercises
drag handoff from the sheet to its contents.

The reporter is opt-in. Among the 117 generated headers for 39 original
apps on Web, Linux and Android, only the three Sentry headers enabled
`EX_SENTRY`. The [import tests](tests/imports.py) check that listing
`local/reporter` alone leaves Hello unchanged and that calling
`startReporting()` without the package fails compilation.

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
WebGPU worker. The [Surface Terminal check](tests/terminal-controls.mjs)
opened four C23 panes with 10,000 lines each. All four Rust panes failed at
`std::thread::spawn` on `wasm32-unknown-unknown`, even with cross-origin isolation.
After closing both panes at each width, six pairs of controls matched.
These pairs are excluded from the totals. Use `--require-panels` to fail on startup errors.

SDUI Demo uses the original demo client and the companion server from
the Rust repository. Build the server once from the repository root.
The test starts it afresh on the same loopback ports for each version.
Both pages receive the real stream snapshots, revisions and sandbox
address. The C23 page replaces only the root document. This test uses
EXACT_REFERENCE to select comparison mode and needs no static reference
directory for SDUI.

~~~sh
cargo build --locked -p exact-sdui-server --example sdui_demo_server
cd c23
EXACT_REFERENCE=/absolute/path/to/rust CHROMIUM_PATH=/usr/bin/chromium \
  EXACT_SDUI_SERVER="$PWD/../target/debug/examples/sdui_demo_server" \
  bun web/test.mjs sdui-demo
~~~

The six views are the initial feed, Study at the top and scrolled to
its data, the changed loan amount, the completed quiz and the closed
artifact panel. Both versions also reject four invalid origins. The
reference document forbids frames, so there is no comparison of the
running pendulum. The standalone test exercises its offline sandbox.
Offline and connected runs have different sandbox addresses.

## Native comparisons

### Linux

The [Linux window check](desktop/README.md#compare-the-native-windows)
compares the GTK 3 and GTK 4 clients in Xvfb. It checks the opening
window at 540 × 480 in both themes and the resized window at 390 × 810
in light mode and 1024 × 810 in dark mode. The default scale is 1.

| Linux app | Identical RGB pairs |
| --- | ---: |
| hello | 4/4 |
| apple-alerts | 4/4 |
| apple-appearance | 4/4 |
| apple-fields | 4/4 |
| apple-images | 4/4 |
| apple-gestures | 4/4 |
| apple-list (offline) | 4/4 |
| apple-navigation | 4/4 |
| apple-tabs (offline) | 4/4 |
| apple-text | 4/4 |
| apple-vectors | 4/4 |
| forma-starter | 4/4 |
| tier2-text | 4/4 |
| web-fixture | 4/4 |
| notes (manifest seed) | 4/4 |
| navigation-forms (offline) | 4/4 |
| studio (offline) | 4/4 |
| product-tabs (shared icon, reduced motion) | 4/4 |
| sdui-demo (local feed) | 4/4 |
| surface-meter (settled Vulkan surface) | 4/4 |
| badge, frame, stocktake (4 each) | 12/12 |
| shop (offline Home request) | 4/4 |

All **96 of 96** pairs matched under the listed conditions.
Apple List and Apple Tabs used `--offline` to block IP sockets in both
clients. These comparisons cover the failure screens. Loaded data still
needs a paired check. The Linux host now preserves the initial size of
a full-height list and allocates percentage widths in simple button rows.
The white tab labels on a white background in the original dark theme
also appear in C23.
Apple Images checks the bundled PNG,
the themed symbol and a failed request to the original loopback
address with no server listening. Product Tabs uses the same Adwaita
scalable spinner icon in both processes with GTK animations disabled.
The [Linux setup](desktop/README.md#compare-the-native-windows) shows
how to make the installed icon available. With only the default GTK 3
icon, the spinner differed by 876 pixels in each scale 1 capture.
After selecting Sort by price, GTK 3 repainted a strip of the radio
button shadow above it. This changed six corner pixels at 1× and twelve
at 2× in light mode. C23 now skips drawing an opaque radio button if
only the strip below it needs painting. The 16 post-click frames matched
with normal redraws. These interactions are outside the table.

The Tier2 Text row covers the initial and resized windows. Separate
checks select the 190, 270 and 330 pt widths. Earlier runs of the Rust
build varied on one scan line at y=347. The comparison keeps every
pixel and reports any variation as a failure.

All **96 additional comparisons** at `--scale 2` matched for the same
24 apps. Together the 192 pairs compare 199,648,800 RGB pixels.
[Notes](desktop/README.md#notes) opens the two original local rows.
Navigation Forms keeps the tabs below the viewport-filling pane. Studio
uses the intrinsic width of the entry and the block layout of its main
element. The last two checks exclude successful service responses.
Apple List and Apple Tabs again used `--offline`. Product Tabs used
the same icon and motion settings as above. The high-density checks
exposed differences in text and SVG rendering in Apple Appearance and
Apple Vectors. The C23 host now uses device-scale text rendering and
the system librsvg library for the affected artwork.

The [interaction comparisons](desktop/README.md#compare-clicks) keep the
first paint after each interaction separate from the forced repaint.
Apple Vectors matched 16/16, Apple Appearance 20/20, Apple Tabs 28/28,
Apple Navigation 8/8, Product Tabs 16/16, Forma Starter 16/16, Notes
16/16, Apple Gestures 16/16, Surface Meter 12/12, Stocktake 12/12 and Tier2 Text 12/12.
Navigation exposed a second Back control and a stretched checkmark.
The GTK host now keeps a single title-bar Back button and respects the
declared layout. The direct comparison matched **172/172** frames and
130,264,200 RGB pixels. The text renderer accounts for the overlay
scrollbar when a column reflows. Limiting pointer redraws on native
buttons to the face or symbol resolved the 626 shadow pixels in Forma
Starter. Keyboard focus still requests a full button redraw.
With `--full-redraw` on both GTK hosts, all **172/172** matched without
an intervening resize. That option changes repaint cost. The comparison
keeps incremental redraws as its default.

### Android

The [Android comparison](android/compare/README.md) runs the original
Kotlin canvas with Rust JNI and the C23 Java activity with C JNI on
the same Android 15 Robolectric graphics backend. Both use libraries
compiled for the Linux JVM. The Hello and Apple Tabs Rust plans matched
the plans in the original ARM64 APKs byte for byte.

| Original app | Identical RGBA pairs | States |
| --- | ---: | --- |
| hello | 1/1 | Opening screen |
| process-identity | 4/4 | Pending, real process ID, refresh pending, same ID |
| frame | 4/4 | Camera explanation, sample, grid, return with access denied |
| stocktake | 2/2 | Empty inventory, sample QR and manual code entry |
| sentry | 1/1 | Ready screen with the original worker and an offline initialization reply |
| koma | 3/3 | Ready, pending and completed with the test window's dimensions. No display capture |
| apple-navigation | 8/8 | Initial header, transparent, hidden, reset, two detail visits and two returns via system Back |
| apple-tabs | 13/13 | Loading, loaded, detail, search, saved, tab return, system Back, covered and uncovered |
| apple-alerts | 6/6 | Initial, Keep, Remove, Cancel, guarded dismissal and resized sheet closure |
| apple-appearance | 10/10 | Pointer overrides, disabled, half and full opacity, two list scrolls |
| product-tabs | 12/12 | Tab changes, radio selection, sorting, reload, progress, promo and inline alert |
| notes | 14/14 | List and detail errors, retries, editing, failed save, successful retry and Back during a read |
| apple-gestures | 24/24 | Swipe, drawer, reorder, cross-list drag, reset, photo pan, double tap, hold, height changes, sheet and remount |
| apple-fields | 3/3 | Opening form and two Next actions with the editable field layer |
| apple-images | 4/4 | Loaded gallery with one pending request, tint change, replacement with cancellation and removal |
| sdui-demo | 1/1 | Artifact preview with the sandbox closed. The remote feed and interactive widgets are outside this count. |
| forma-starter | 5/5 | Initial, all three text actions and the add symbol |
| apple-text | 1/1 | Headings, clamping, line heights, literal spaces, decoration, opacity and a horizontal strip |
| apple-vectors | 6/6 | Initial, stroke change, disable, enable, toggle back and update a separate counter |
| apple-list | 13/13 | Search delay, results, cancellation, four pages, end of list and return to the top |
| studio | 8/8 | Board, refused selection, refresh, deselection, color edit, refusal and retry |

All 52,887,120 pixels, label counts and test ID counts matched.
Both hosts also matched on keyboard and autofill settings in all 25 states with visible fields.
Apple List checks offscreen rows at fixed scroll offsets using the four original JSON replies with 160 records.
The [Reorder tab](android/compare/README.md) keeps offscreen rows mounted and accepts a drop into the empty Done list.
Notes preserves fixed colors, caption sizes and text alignment on blur. Opening another note leaves focus off the title.
Before the product reply arrives, the test opens a detail, covers and uncovers it, then uses system Back
to return to the pending list. Some states share the same image.
The viewport was 402 × 920 at mdpi in light mode with font scale 1
and zero system insets. The test controls product, list and note responses.
It excludes open dialogs, the software keyboard, system bars, hardware,
device fonts and other screen sizes.
The [widget tests](android/tests/README.md) exercise more examples
with controlled inputs and have no Rust dependency.
The [Files diagnostic](android/compare/README.md#files-diagnostic) is excluded. The Rust native loader rejects the original fragment link.

## Remaining Web references

The Rust Web publisher refused 16 examples in the configurations tested.
The same 16 also failed with the Rust `--embed` option. The C23 behavior
checks run for every app in the table.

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

Surface Terminal is the seventeenth missing comparison. Its published
reference has the startup failure described above.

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
