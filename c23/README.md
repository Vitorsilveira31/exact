# Exact in C23 · experiment

The experimental compiler reads the original Contract source and generates
C for the selected screen and its actions. **4 of 60 application entry
points** currently build an initial tree. See the [app inventory](COVERAGE.md)
for the first failure in each remaining app. All examples use their original
source files.

* [Hello](../apps/hello/app.contract) displays “Hello world”.
* [Select Walk](../apps/select-walk-fixture/app.contract) exercises nested
  components, padding, props and forwarded slots.
* [Windows Desk](../apps/windows-desk/app.contract) edits the title and body
  and switches between samples. **Save As only clears the dirty indicator.
  It writes no file.** File dialogs, changing the editor font and pinning
  an OS window belong to the original Windows presenter.
* [Material Specimens](../apps/material-specimens/app.contract) displays
  its launch instructions. Select one of the 21 supported controls at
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
| [Linux](desktop/README.md#linux) | GTK 3 and pkg-config. GTK draws the widgets using a subset of Exact's neutral metrics. |
| [Android](android/README.md) | Android SDK and NDK, JDK, zip. Java views call C through JNI. The APK uses a local debug key. |
| [Web](web/host.js) | The DOM and the original stylesheet. This path has its own event adapter. |
| [iOS and macOS](apple/README.md) | Xcode, UIKit and AppKit. Pending testing with Apple SDKs. |
| [Windows](desktop/README.md#windows-x64) | MinGW-w64 and Win32. Pending testing on Windows. |

These adapters do not yet reproduce every detail of Exact's renderer.
In particular, GTK replaces the Linux painter and Android uses native
widgets with selected Material drawing rules. Assess screenshots separately
from state and event tests. No binary includes the Rust implementation as
a fallback.

## Coverage

* A root component and stateless local components with props and slots,
  typed scalar state, small string lists, pure functions,
  derived values, actions with parameters, local bindings, conditionals,
  templates and a subset of string operations. Numeric values are signed
  32-bit integers. Arithmetic supports addition, subtraction, multiplication,
  remainder, minimum and maximum.
* One root, rows, columns, text, headings, buttons with text or the add
  symbol, text inputs, checkboxes, radio controls, lists, selectors and
  multiline fields. These controls have been exercised on the web, Linux
  and Android. The Apple and Win32 hosts cover a smaller subset. Layout
  includes padding, gap, flex, start alignment and selected dimensions.
  `for item, i in items key=i` reserves
  a fixed number of views. Hosts refresh existing widgets on each event.
* One model per process. All assignments read the pre-event state and
  commit together. Invalid arithmetic and capacity overflow cancel the
  event. Strings hold at most 1,023 UTF-8 bytes. Lists hold up to 16 items
  of 255 bytes each. The tree has at most 512 nodes, including hidden rows.
  State precedes derives, then actions and the view.
* The generated header in `c23/build/app.h` contains only the selected
  program. It is private to this build. The C path does not consume Rust
  plans, `app.json`, external components, modules, resources, persistence,
  networking, routes, TypeScript logic, full CSS, SVG or motion. Larger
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
[semantics fixtures](../semantics/corpus) and two boundary tests.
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
The second run only reads the existing references. Omit sample names in
both commands to compare all cases. Each test runs the same interactions
and compares PNG bytes from Chromium. This comparison isolates the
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
