# Exact 3 host checks

Use [the C23 compiler](README.md#build-an-app) to check a Contract for a target.
The results below cover the [original examples](COVERAGE.md) and
[63 nested entry points](COVERAGE.md#nested-compiler-comparison).

Each row counts one decision per input per host across Web, Linux and
Android. The same program can be accepted on one host and refused on another.

| Inputs | Both accept | Both refuse | Disagree |
| --- | ---: | ---: | ---: |
| 39 apps and 63 nested entry points | 243 | 63 | 0 |
| 65 [standalone Contracts](README.md#standalone-contracts) | 115 | 80 | 0 |
| 9 [additional fixtures](#additional-contract-fixtures) | 15 | 12 | 0 |
| 578 [invalid Contracts](#invalid-contracts) | 0 | 1,734 | 0 |
| **Total** | **373** | **1,889** | **0** |

## Top-level compiler comparison

The [survey](tests/nested_targets.py) can check all 39 original
non-game apps. It compares the exit status of the Rust CLI and the C23
compiler on each host. The C23 check reads the Contract, the manifest
and selected project files. It runs without Rust, Node or a JS engine.
For Tier2 Text the survey supplies a temporary app identity to both
compilers. The Web check in Rust also needs the generated reporter SDK.

| Host | Both checks accept | Both checks refuse | C23 headers generated |
| --- | ---: | ---: | ---: |
| Web | 20 | 19 | 39 |
| Linux | 26 | 13 | 39 |
| Android | 25 | 14 | 39 |

Together with the 63 nested entry points, **243** host checks accepted
the input and **63** refused it on both compilers. All **306** decisions
agreed. These are 102 inputs tested on three platforms. This compares
acceptance only. It does not compare diagnostic wording, program output,
screenshots or network requests. Normal C23 builds still have additional
providers and controls and can generate headers in 54 of the refused cases.

## Apple compiler comparison

On macOS, the C23 compiler and the Rust CLI agreed on all 78 host checks
for the 39 original apps. Both accepted 59 inputs and refused 19. The
separate `--target` mode generated all 78 headers. These results measure
compiler acceptance only. They do not cover rendering or runtime behavior.

| Inputs | Host | Both accept | Both refuse | Only Rust accepts | Only C23 accepts |
| --- | --- | ---: | ---: | ---: | ---: |
| 39 original apps | macOS | 29 | 10 | 0 | 0 |
| 39 original apps | iOS | 30 | 9 | 0 | 0 |
| 63 nested entry points | macOS | 59 | 2 | 2 | 0 |
| 63 nested entry points | iOS | 60 | 2 | 1 | 0 |
| 65 standalone Contracts | macOS | 34 | 20 | 9 | 2 |
| 65 standalone Contracts | iOS | 33 | 18 | 12 | 2 |

The nested survey reports three differences and exits with an error.
On macOS, C23 refuses the device collection in
[local Notes](../apps/notes/fixtures/local/app.contract). On both hosts,
C23 refuses the authenticated HTTP request in
[Notes release](../apps/notes/release/app.contract).

The [standalone survey](tests/native_corpus.py) reports 25 differences
and exits with an error. It pairs each Contract with a temporary manifest
and omits sibling providers. For example, only C23 accepts
`focus-bubble.contract` on both hosts.

Run from `c23/` with the Rust CLI, TypeScript tools and Stocktake
dependencies described [below](#repeating-the-comparisons).

~~~sh
make build/contract
python3 -B tests/nested_targets.py build/contract --rust "$RUST_EXACT" --hosts macos ios --examples
python3 -B tests/nested_targets.py build/contract --rust "$RUST_EXACT" --hosts macos ios
python3 -B tests/native_corpus.py build/contract --rust "$RUST_EXACT" --hosts macos ios
~~~

## Workers and local modules

The following examples illustrate why header generation can succeed
for an app that fails the host check.

* On Web, [Sheet](../apps/sheet/app.ts) declares mutable arrays at the
  top level. [Fieldbook](../apps/fieldbook/app.ts) initializes a constant
  from an imported alias. The [Web tests](tests/check_ts_worker.py)
  also cover local variables, comments, literals and allowed initializers.
* On Android and iOS, Fieldbook's TypeScript entry point lacks six
  operations, including `listNotes` and `saveNote`. Both desktop stores
  supply them. On macOS, `host.macos.storeSources` lists the operations
  owned by `store.rs`. The [export tests](tests/check_exports.py) check
  this partition, aliases, re-exports and repeated uses of one operation.
* On Linux, both checks reject [Sentry](../apps/sentry) because the
  original `local/reporter` package lacks a Linux provider. The C23
  build supplies a [local adapter](desktop/README.md#sentry-local) for
  this example. It does not add a provider to other apps.
* On Web, the [Caltrain](../apps/caltrain/app.contract) station query
  reads a selection that can change at runtime. The Rust Web publisher
  cannot precompute that query once for the life of the page.
  The [argument tests](tests/check_bake.py) also use the data fixture's
  original Rust module with direct, derived and unrelated state writes.

The [host](tests/check_targets.py), [Android](tests/check_android.py),
[example](tests/check_apps.py) and [package](tests/package_targets.py)
probes cover further cases. Local provider and worker inspection uses
POSIX file APIs. It handles a subset of direct imports, declarations and
exports. It does not typecheck a TypeScript project, traverse all imports,
build Cargo dependencies or evaluate arbitrary app code. C23 only runs
operations with an implementation in its compiler and hosts.

## Invalid Contracts

The [rejection survey](tests/rejections.py) reads every program in the
[Exact rejection corpus](../contract/corpus/rejects.txt). The Rust CLI
rejected all 578 programs on each of the three targets. The table counts
decisions regardless of which diagnostic a compiler returned.

| Target | Both rejected | Only Rust rejected |
| --- | ---: | ---: |
| Web | 578 | 0 |
| Linux | 578 | 0 |
| Android | 578 | 0 |

The regular `make test-compiler` suite runs all **1,734 rejection checks**
without invoking Rust. Supply `RUST_EXACT` to repeat the comparison with
the reference CLI. A platform can reject a program before reaching the
invalid expression. The following tests also check individual diagnostics
and nearby valid inputs to catch overly broad refusals.

* [Views](tests/view_checks.py) exercise component arguments, names in
  inactive branches, slots, accessible names, menus, lists, tables and
  horizontal scrolling. The same source can have different outcomes by
  host. For instance, Linux refuses `scroll-start` on a horizontal scroll.
* [Styles and gestures](tests/style_check.py) include invalid style values,
  design tokens, literal gesture clauses and handler compatibility.
  A gesture computed at runtime still needs separate validation.
* [Commands](tests/commands_check.py) and [tasks](tests/tasks_check.py)
  cover repeated sends, command arguments, delays, gates and change cycles.
  Send analysis handles unconditional calls and nested blocks. Independent
  conditional blocks may still issue more than one send.
* [Collections](tests/collection_checks.py) and [providers](tests/providers_check.py)
  check list bounds, reorder keys, geometry inputs and worker fields.
  The resource identity check covers GET arguments and conditions.
  POST bodies and account partitions need more coverage.
* [Assertions](tests/asserts_check.py) exercise closed scalar expressions
  and single-expression functions. Use `--test-asserts` to execute
  assertions outside the static evaluator's subset.

The short smoke test also covers declarations and layout reads. A file with
routes reserves the record names `Router`, `Tab`, `Entry`, `Params` and
`SharedFiles`. The [cycle tests](tests/action_cycles.py) exercise direct
and indirect calls, including callbacks with the same action name in
different components. The [host tests](tests/check_targets.py) cover
valid alternatives such as a literal route before a parameterized one,
locations supplied at runtime and keyframes declared after their use.
Android rejects step easing in animation shorthands during `--check`.
Ordinary C23 generation keeps the experimental behavior.

To repeat the full survey, run the following from `c23/`. The survey prints
each unexpected acceptance with the one-based fixture number and exits
with failure on a difference. Omit `--rust "$RUST_EXACT"` to test
against the rejection corpus without invoking Rust.

```sh
python3 -B tests/rejections.py build/contract --all --rust "$RUST_EXACT"
```

## Additional Contract fixtures

The [fixture test](tests/fixture_targets.py) reads the nine original
[Contract test files](../contract/tests/fixtures) as isolated apps. It
uses the same minimal app identity for both compilers. On Web both
accepted six and refused three. Linux accepted four and refused five.
Android accepted five and refused four. The C23 generator also emits
`section-reorder` for Linux and Android as an experimental extension.

### Tap coordinates

In [Tap Positions](../contract/tests/fixtures/tap-positions.contract),
two instances of the same photo component take different actions. The first
reports the local horizontal tap coordinate. The second adds seven.
The [model test](tests/tap_positions.py) exercises both axes and a partially
applied action. Both compilers refuse this gesture on Linux.

The [Chromium test](tests/tap-positions.mjs) also covers
[Mounted Taps](../web/tests/fixtures/mounted-taps.contract). It exercises
mouse and touch input, a transformed target, cancellation and keyed row
replacement. All six screenshots matched the Rust Web build. These are
additional fixtures outside the top-level app screenshot count. The tests
do not cover every combination of competing gesture recognizers.

The Rust publisher uses a separate motion module for these two Contracts.
For a prebuilt reference, set `EXACT_WEB_TAP_MOTION_WASM` to the absolute
path of the upstream `exact-web-motion` module built with the
`tap-position` feature. The ordinary motion module lacks the tap position
export. C23 builds require neither module. From `c23/`, run

~~~sh
python3 -B tests/fixture_targets.py build/contract --rust "$RUST_EXACT"
python3 -B tests/tap_positions.py build/contract --rust "$RUST_EXACT"
EXACT_WEB_MOTION_WASM="$EXACT_WEB_TAP_MOTION_WASM" bun tests/tap-positions.mjs --compare
~~~

## Reused route groups

The [Editor Steps fixture](../contract/tests/fixtures/editor-steps.contract)
mounts the same two routes in both the cards and archive editors. Calling
`path("./picker")` in the archive editor uses the current archive item ID.
For example, opening `/archive/7/edit/sentence` directly creates the archive
and editor visits. The first Back returns to `/archive/7/edit`. Choosing
Pick then opens `/archive/7/edit/picker`, and Done returns to the same editor.

The [fragment checks](tests/route_fragments.py) compare 13 inputs per host,
including forward declarations, additional typed parameters, missing children
and recursive fragment calls. The [C model test](tests/route-fragments.c)
checks the URLs, link targets, visit identities and Back behavior for each
host. Browser session history and platform sheet animations are separate.

## Layout reads

On Web, Linux and Android, `frame` and `measure` can read layout inside an
action. A pure function that calls either remains invalid even if the
compiler inlines it into an action. `frame(target)` accepts a string from
state. `measure("box")` requires a literal ID so the host can prepare the
answer before dispatch. Parentheses around the literal are valid.

The [host tests](tests/check_targets.py) compare 30 such decisions with
Rust across these three targets. They use the original
[rejections](../contract/corpus/rejects.txt), test valid alternatives and
check normal header generation. The [Web tests](tests/geometry.mjs)
exercise resizing, focus, hidden elements and repeated IDs in separate rows.

## Isolated Web inputs

The [Web comparison](tests/contract-reference.mjs) tests both C23
`--check web` and header generation against `exact check web`. The
inputs use temporary app identities without sibling data or assets.
The 254 Web tests, 93 engine fixtures and 34 native host inputs gave
**311 shared acceptances and 70 shared refusals**. For example,
[literal-encoder](../web/tests/route-requests/literal-encoder.contract)
reads the fragment of the current address. A single route that depends
on the incoming URL can render at request time even with no actions or
authored state. The [interaction test](tests/query-window.mjs) opens six
fragment variants in Chromium.

The separate [Contract corpus](COVERAGE.md#standalone-compiler-fixtures)
matched all 65 Web decisions. Both checkers now refuse the same five
sources that C23 can still publish experimentally. These include an
unsupported Apple symbol, inline image alignment, shared element motion,
a swipe without a gesture on the same element and a dynamic fallback
in a single route tree without session history. These checks do not
cover all routing combinations or guarantee identical diagnostics.

## Repeating the comparisons

To repeat the comparison from `c23/`, prepare the upstream TypeScript
tools, the Stocktake dependencies, the reporter SDK, `exact-web-bake`
and its Rust `wasm32-unknown-unknown` build dependencies. Set
`RUST_EXACT` and `EXACT_WEB_BAKE` to absolute executable paths.
Set `SENTRY_SDK` to the generated `sdk.generated.mjs` if it is outside
the original app. The survey stops on a missing tool or a mismatch.
If the Rust CLI skips `app.ts`, the survey stops even when the CLI exits
successfully. Set `EXACT_TS_TOOLS_DIR` to the directory containing the
versioned TypeScript toolchain. Fieldbook illustrates why this matters.
Android expects exports including `checkpointDraft`, which its `app.ts`
does not provide. Skipping that check would incorrectly count it as accepted.
For the gesture probe the Rust checker can use a prebuilt motion module
via `EXACT_WEB_MOTION_WASM`. The default C23 tests require no Rust tools.

~~~sh
make build/contract
make check-contract-web RUST_EXACT="$RUST_EXACT"
python3 -B tests/check_targets.py build/contract --rust "$RUST_EXACT"
python3 -B tests/rejections.py build/contract --all --rust "$RUST_EXACT"
python3 -B tests/view_checks.py build/contract --rust "$RUST_EXACT"
python3 -B tests/style_check.py build/contract --rust "$RUST_EXACT"
python3 -B tests/commands_check.py build/contract --rust "$RUST_EXACT"
python3 -B tests/tasks_check.py build/contract --rust "$RUST_EXACT"
python3 -B tests/asserts_check.py build/contract --rust "$RUST_EXACT"
python3 -B tests/providers_check.py build/contract --rust "$RUST_EXACT"
python3 -B tests/collection_checks.py build/contract --rust "$RUST_EXACT"
python3 -B tests/route_fragments.py build/contract --rust "$RUST_EXACT"
python3 -B tests/action_cycles.py build/contract --rust "$RUST_EXACT"
python3 -B tests/check_apps.py build/contract --rust "$RUST_EXACT"
python3 -B tests/nested_targets.py build/contract --rust "$RUST_EXACT"
python3 -B tests/nested_targets.py build/contract --rust "$RUST_EXACT" \
  --examples --sentry-sdk "$SENTRY_SDK"
python3 -B tests/check_bake.py build/contract --rust "$RUST_EXACT"
~~~

For the three isolated Web surveys, install Bun and the Web test
dependencies and export `RUST_EXACT` in the shell. The last command
also needs Chromium. Set `CHROMIUM_PATH` to the local executable.

~~~sh
make -s survey-web
bun tests/engine-frames.mjs --list
bun tests/host-contracts.mjs --list
bun tests/contract-views.mjs --compare-controls route-requests/literal-encoder
~~~
