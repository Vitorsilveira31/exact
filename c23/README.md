# Exact in C23 · experiment

The C23 path compiles a subset of the original Contract language to a
self-contained C program. It builds the existing Hello screen by default.
It can also run the existing counter, text input and conditional view tests
and several Material specimens. Use the same source files as the Rust
build. Leave unsupported programs unchanged so that a missing feature is
visible in the compiler diagnostic.

The compiler and runtime build without Cargo, Rust, a game engine or a
JavaScript engine on native devices. The rest of this checkout remains
available for reference. The commands below use only the experimental
path. The root Exact CLI still runs the original toolchain.

## Run an existing app

Use GNU Make and a C23 compiler such as GCC 14 or Clang 19. Run these
commands at the root of the checkout. `APP` is relative to `c23/` or an
absolute path. Each build selects one Contract. Finish a build before
starting another for a different app in the same checkout.

```sh
make -C c23
c23/build/exact

make -C c23 headless APP=../semantics/corpus/counter.contract
c23/build/exact tap inc tap add

make -C c23 linux APP=../semantics/corpus/counter.contract
c23/build/exact-linux

make -C c23 android APP=../apps/material-specimens/specimens/filled-button.contract
make -C c23 web APP=../semantics/corpus/counter.contract
python3 -m http.server 3000 --directory c23/build/web
```

The first command prints the tree for [Hello](../apps/hello/app.contract).
The [counter](../semantics/corpus/counter.contract) should display
`hi!: 7 (14)` after Inc and Add. For the web build, use Clang with
`wasm-ld` and Bun as pinned in the root package.json. Open
[localhost:3000](http://localhost:3000) after starting the server.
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

* One component, typed scalar state, small string lists, pure functions,
  derived values, actions with parameters, local bindings, conditionals,
  templates and a subset of string operations. Numeric values are signed
  32-bit integers. Arithmetic supports addition, subtraction, multiplication,
  remainder, minimum and maximum.
* One root, rows, columns, text, headings, buttons with a text title, text
  inputs and checkboxes. Layout covers a subset of padding, gap, flex,
  start alignment and field widths. `for item, i in items key=i` reserves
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
390 px light and 1024 px dark viewports under `build/screens/`.
Set `EXACT_REFERENCE` to an absolute directory containing the original
web builds of Hello and Counter at `hello/index.html` and
`counter/index.html` to compare their screenshots byte for byte.
The [GTK tests](desktop/README.md#run-the-original-fixtures-under-xvfb)
and [Android widget tests](android/tests/README.md) use the same sources.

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
