<!-- Published on exact.expo.dev. Keep contributor notes, LLPs, and checklists in README.md or issues/. -->

# Build an app and check a mobile update

Run these commands in the app directory. Setup checks host prerequisites.
It does not check signing identities or the availability of store exporters.

```sh
exact setup --check
exact fmt --check app.contract
exact check app.contract --json
exact verify
exact build web --release --profile direct
```

The web needs no platform SDK on any computer. For a website, the last
command is the release: it writes the site to `.exact/build/web/` in the
app directory.

## Inspect mobile releases

```sh
exact build ios --release --profile app-store --plan --json
exact build android --release --profile play --plan --json
```

Exit zero means the plan completed. Read `result.state` and `result.blockers`.
Without a prepared input these plans are `blocked`. Follow the
[store guide](store.md) to prepare a module or archive, export locally
and review optional service handoffs. Development stamping still uses
the matching iOS host pack.

A game runs the same commands: `exact check` and `exact verify` cover its
Contract HUD, and `exact build web` adds the world only when `web_worlds` in
`app.json` names a built game directory.
[Package the game](../../web/AUTHORING.md#package-a-game-and-its-contract-hud)
to build the HUD and the world together. The `app-store` and `play` plans report
`permits_native_code_ota: false`: a store release takes no compiled Rust
through an update, so a change to a game's simulation ships as a new store
build. The [Play worker](store.md#prepare-on-a-trusted-checkout) packages
the Android renderer when the app declares a world.

## Opt a build into signed updates

Place the release operator's `delivery.json` in the app directory before
building. The file (at most 32 KiB) carries the signed
trust root (`root_text` and `root_version`), `domain`, `channel`, an
HTTPS `origin` URL (or literal loopback HTTP for local testing), and the
build's `target`, `runtime_abi`, `plan_format` and `schema_version`.
Omit credentials, query strings and fragments from the URL.

- On iOS, the [Mac worker](store.md#prepare-on-a-mac) validates and
  bundles the file when it builds a native app from source. The prebuilt
  development host used by `exact build ios` refuses it. The build adds
  what the app's plan needs to the bundled file's `linked_capabilities`,
  under `host.ios.v1` and `exact.module.v1` (see
  [Sign an iOS update](#sign-an-ios-update)). Do not declare these names
  yourself.
- On macOS, build from source without a host pack, collections or bundled
  HTML pages to include the validated file. The build adds the host
  features it linked to the bundled file's `linked_capabilities`, under
  `host.macos.v1` and `exact.module.v1` (see
  [Sign a Mac update](#sign-a-mac-update)). Do not declare these names
  yourself.
- Static web builds validate and bundle the file unless you build a
  fragment. The generated page stages updates and displays the embedded build.
- Linux reads `delivery.json` only when `host.linux.updates` is set in
  `app.json`. See [Linux signed updates](../../docs/site/pages/platforms/linux.md#signed-updates).
- On Android, build from a source checkout. The builder adds the host
  features it linked to the bundled file's `linked_capabilities`, under
  `host.android.v1` (see [Sign an Android update](#sign-an-android-update)).
  Do not declare these names yourself. An app has one
  `delivery.json`: the builder leaves out a file for another target and
  warns, so put the file for `android-arm64` in place before an Android
  build. It refuses the file for an app with
  a world, `openURL` or requests that start at launch. An installed
  toolchain has no update library: `exact build android` leaves the file
  out and warns, also with `--plan`. Add `--strict` to stop before
  packaging. A bundle for Google Play takes updates like an APK. Google's
  rules on what an app may download still apply. The APK grows by about
  6 MB (3 MB compressed), because it holds the update library and an
  engine for any plan instead of only its own.

### Let updates use new expressions

An iOS or Mac release contains the expressions of its own screens and actions
and no others. An update that changes `count == 1` to
`count > 0 && count < 3`, or adds a line of text, then needs a new binary. To
let later updates use any expression, add this to `app.json` before the
release build:

```json
{
  "host": {
    "ios": { "updates": { "expressions": "any" } },
    "macos": { "updates": { "expressions": "any" } }
  }
}
```

The setting applies when a release build includes `delivery.json`. Other
builds ignore it. An installed binary keeps what it was built with, so the
setting helps from the next binary on.

Updates to that binary can use every operator and function that the
platform supports, new text, and new calculations in `derive`s and
actions. These changes still need a new binary:

- a kind of style value that the binary does not read, such as the first
  `padding-top="env(safe-area-inset-top)"`
- a kind of element, attribute, event, command or declaration that the app
  uses nowhere yet, such as its first `input`, `if`, `for`, `disabled`,
  timer or `fetch`
- an `input` with a `type` that the app uses nowhere yet, or its first
  switch, stepper, `textarea`, `label` or `dialog`
- the first `input` whose `type` depends on a function call, such as
  `type=(name.includes("@") ? "email" : "text")`
- the first `text` inside another `text`, and the first `text` that holds an
  image or an element with padding, a border or a background
- native parts, permissions and modules that the binary lacks
- [values that the build writes into the app](#values-that-an-update-cannot-change)
- a function that a later version of Exact adds
- the first `testId`, if UI tests have to find it. The check does not report
  this one.

Run the [check for each installed build](#check-expressions-and-style-values-for-an-ios-build)
before you publish an iOS update. It names what the binary lacks. An iOS
app also refuses an update with a missing kind when it next starts, keeps
the release that it ran before, and names the kind in its log, for example
`node.TextInput` for a first `input`. A Mac app writes the same reason to
standard error, and returns to its last good release after two failed
launches.
Neither notices a changed value that the build writes into the app.

The binary grows by the part of the evaluator that the app does not use
itself. Hello grows most, because its own release cannot even change its
text. For arm64 devices we measured these executables:

| App | Without the setting | With the setting |
| --- | --- | --- |
| Hello, one line of text | 1.62 MB | 3.19 MB |
| One `state` and one condition | 3.15 MB | 3.57 MB |
| [Shop](../../apps/shop/README.md) | 8.78 MB | 8.83 MB |

Android, Linux and web apps evaluate any expression that an update brings
and need no setting. The same holds for an iOS app with a `canvas`.

### Create a trust root

The installed CLI signs updates offline. For a new stream, save the build inputs in
`config.json`. Replace the example domain, origin and binary values with
those of the app. Include any installed `grants` and `linked_capabilities`.

```json
{
  "domain": "com.example.notes",
  "channel": "stable",
  "origin": "https://updates.example.com/notes/update.json",
  "target": "ios-arm64",
  "runtime_abi": 1,
  "plan_format": 7,
  "schema_version": 1
}
```

On an offline machine, choose a new directory under a private parent.
The signer saves unencrypted Ed25519 PKCS#8 keys. Keep the entire
directory outside the checkout and any published files.

```sh
exact keys config.json --out ../private/notes
cp ../private/notes/delivery.json ../my-app/delivery.json
```

Only `delivery.json` goes into the app. It contains the signed public
root, valid for 90 days. Keep `root.pk8` offline. Transfer the
`release` directory privately to one signing machine and preserve its
sequence file between updates. Use one directory per target and channel.
This example creates the initial root only. Plan a root rotation or
a replacement binary before expiry.

### Sign an update

Prepare the manifest and blobs described below. Sign an initial recovery
snapshot of the embedded generation with sequence 1. For a successor,
use the digest approved by `exact push --check` and a higher sequence.
Supply the source revision that produced the manifest and the build’s
`delivery.json`. For the recovery snapshot, compute the SHA-256 of the
reviewed manifest bytes and use it as `approved_sha256`.

```sh
exact sign next/manifest.json --keys ../private/notes/release \
  --bootstrap delivery.json --sha256 "$approved_sha256" \
  --sequence 2 --commit "$revision"
```

The signer checks the exact manifest bytes, signs targets and a timestamp
valid for up to 24 hours, verifies the result against the build and
writes `next/update.json` beside the manifest. It refuses to overwrite a
file. If writing fails after reserving a sequence, use a higher one.
Keep the private keys and sequence file together on the signing machine.
Stage the update to check its blobs and compatibility before publishing.

### Sign an iOS update

Build the candidate from source with the same `delivery.json`. Take two
parts of the manifest from the files at the top of the built app:

- Copy `linked_capabilities` from its `delivery.json` unchanged.
- Copy every entry of its `delivery-assets.json` into the manifest's
  `assets`, beside `evolution.json`, and publish the files as blobs. The
  entries are `hello.plan` (`origin.plan` for an app with an origin
  collection) and `vectors.bin`, and `app.ibc` and `launch.exls` if the app
  has them. An app downloads only the blobs it does not have.

`vectors.bin` holds the app's drawings. A plan names a drawing by its place
in the app, so an element added above an `svg` changes the numbers, and each
plan needs the file from its own build.

`linked_capabilities` has names that start with `exact.module.v1.` for
native modules the build links (such as a `local/` module or `@exact/maps`)
and for [the `app.json` settings the build
records](#values-that-an-update-cannot-change).

The list can also hold these names, which start with `host.ios.v1.`:

- `host.ios.v1.vectors`, for an app with an `svg` or an icon drawn from a
  template. The installed app then refuses every update without a
  `vectors.bin`.
- `host.ios.v1.vectors-<part>`, for each part of the drawing code that only
  some apps have. `clips` is for a clip or a mask, `gradients` for a gradient,
  `moving` for a transition or for dashes with a computed list, offset or
  outline, and `color:<name>` for a system colour. An installed app has only
  the parts that its own drawings need. It refuses an update with another
  part, so ship a new binary with the first drawing that uses one.
- `host.ios.v1.file:font-stacks.json#<sha256>`, for an app with its own
  `font-family` lists. An update cannot bring fonts, so the installed app
  refuses an update with another list and keeps its current release. Ship a
  new binary for new fonts.
- `host.ios.v1.routes#<sha256>`, for an app with split widths, or with sheet
  stops, sizes or options. See
  [values that an update cannot change](#values-that-an-update-cannot-change).
- `host.ios.v1.worlds:<name>#<sha256>`, for an app with worlds. `<name>` is
  the world of a `canvas` that names none. The same section describes it.
- `host.ios.v1.widget:<kind>#<sha256>`, for each entry of `widgets`. An
  update cannot bring a widget, so the installed app takes only updates with
  the same widgets, for example not one with
  `widget card, which only a new binary can change`. A name for each entry of
  `live_activities` starts with `host.ios.v1.activity:`.

An app refuses an update that lists a name its own `delivery.json` lacks,
for example with `capability host.ios.v1.vectors`. A binary from a build
that did not record these names keeps its own drawings, so ship a new
binary once to update them.

`exact push --check` refuses an iOS candidate whose `vectors.bin` is not the
file of its plan. It also refuses one that leaves out a name its plan needs,
unless its drawings, font lists and route settings have the same numbers as in
the `--recovery` release. You can leave a name out in that case to reach a
binary without it. Such a binary keeps the drawings it was built with, so pass
the snapshot of its embedded generation as `--recovery`, also for a later
update. The check cannot tell a world from a `canvas` that the app draws: leave
out `host.ios.v1.worlds` only if no element above a `canvas` came or went. The
check reads `hello.plan` only, so compare the parts of an app with an origin
collection yourself.

### Sign a Mac update

For a direct release on Apple silicon, [create a trust root](#create-a-trust-root)
with `"target": "macos-arm64"` and an origin ending in `/update.json`.
Use a separate origin directory and release keys for each native build.
To change text and calculations later, [allow new expressions](#let-updates-use-new-expressions)
before you ship. Keep the original `delivery.json` in the app source and
save the shipped `.app` or its `Contents/Resources/delivery.json`.

After editing Contract or TypeScript, run these commands from the app
directory with a CLI built from source on a Mac. Here the shipped release
has sequence 1. Use the revision that produced the edit for `revision`.

```sh
exact push macos --against ../shipped/Acme.app --check
exact push macos --against ../shipped/Acme.app \
  --keys ../private/acme/release --sequence 2 --commit "$revision" --out ../origin
```

The check builds a private unsigned release. It compares the candidate's
`linked_capabilities` with the shipped build and verifies the plan, drawings
and any TypeScript bytecode against the candidate's asset list. To publish
only the bytes you checked, pass the reported digest with `--expect`.
You can omit `macos` if `app.json` lists `host.macos`.

The second command repeats the check, signs the update, reserves its
sequence and writes `blobs/<sha256>` before replacing `update.json` in
`../origin`. Serve that directory at the configured origin. Keep old blobs
available for downloads in progress. The app checks after its first frame
and runs the update on the next launch, even offline. The executable and
any helpers stay in the installed bundle.

If the check names a missing feature such as `host.macos.v1.tooltips`,
remove the change or ship a new executable. A refusal at this step leaves
the sequence and the published update alone.

The list covers the host selection and the engine's native tables. The
installed app still checks other engine tables, such as expressions and
properties, when it opens the plan, and returns to the last good release after
two failed launches. An app with its own `font-family` lists names the digest
of its font table, so it refuses an update with another one. The list also
names the digests of the [route settings and canvas
worlds](#values-that-an-update-cannot-change). A Mac app whose build recorded
no features refuses every update that lists them, and one that keeps its
drawings in the app refuses an update with drawings (`capability
host.macos.v1.vectors-file`). Give both a new executable. A candidate built
with [`host.macos.updates`](#let-updates-use-new-expressions) lists
`host.macos.v1.core.any_expression`, so build it without the setting for an
installed app that lacks it.

### Sign an Android update

An APK runs only the host features its build linked. Build the candidate
from source with the same `delivery.json`, and take the manifest's parts
from its APK, which is a ZIP archive:

- Copy `target`, `runtime_abi`, `plan_format`, `grants` and
  `linked_capabilities` from `assets/delivery.json` unchanged. The last one
  names the features the candidate's plan selected, its bundled images,
  fonts and videos with their digests, and the digests of the files in
  the next step.
- Copy `assets/delivery-assets.json` as the manifest's `assets`. Publish
  `app.plan` and every other file it lists. These can include `app.ibc`,
  `vectors.bin` and `app.collection`. An APK with a collection requires
  the declaration from the same build as the update's plan.
- Set `schema` to the versions of the app's saved data that the update
  reads and writes. For the `schema_version` 1 in `delivery.json` it is
  `{"min_read": 1, "max_read": 1, "writes": 1}`.

Add `evolution.json` to the assets if you [check the update against the last
one](#check-one-pair-of-updates). Use the SHA-256 of the manifest's bytes as
`approved_sha256`, and pass the installed APK's `assets/delivery.json` to
`exact sign`. Publish the resulting `update.json` at the `origin` URL and
each blob at `blobs/<sha256>` in the directory that contains it.

The signer and the installed app refuse a manifest without the list, and
one that names something the installed APK lacks, for example `capability
host.android.v1.video`. The app keeps its current release. Ship a new APK
instead, or remove the feature from the update. If the name starts with
`host.android.v1.schema`, the compiler changed: build the update with the
Exact version of the APK. An app that has TypeScript in its APK also needs a
new APK to remove the last of it.

The app checks the origin once in each launch, after its first frame, and
runs an update from the next launch. It returns to the last release that
ran for 30 seconds, or to the one in the APK, at once if it cannot open
the update, and after two launches in a row that crash before their first
frame or within 30 seconds after it. Android 11 and later tell the app how
it ended, so memory pressure, a swipe from recents and a reinstall do not
count. On Android 10, a launch that ends before its first frame counts
whatever ended it.

A new APK starts with the release inside it and drops the updates that the
device took for the APK before. It then takes the published update like a
new install, unless the device had dropped it. A dropped update needs a
higher sequence to run again, also after a new APK. Before you build an
APK that is newer than the published update, set `targets_seq_floor` in
`delivery.json` to that update's sequence. The APK then refuses it and
every earlier one, and waits for a higher sequence.

### Values that an update cannot change

An iOS or Mac build writes the split widths, sheet stops, sheet sizes and
sheet options of a route into the app under the number of the route. On iOS, a
page that sets its own `detents` has them under its place in the app.
`linked_capabilities` names the digest of these settings, as
`host.ios.v1.routes#<sha256>` or `host.macos.v1.routes#<sha256>`. The
installed app refuses an update with other settings or numbers, with `route
settings, which only a new binary can change`, and keeps its current release.
Ship a new binary for an update that does one of these:

- changes, adds or removes such a setting
- adds or removes a route above a route that has one
- adds or removes an element above a page that sets its own `detents`

A new route below them, or a new text on a screen, needs no new binary.

In an app with worlds, the build also writes which world a `canvas` shows
under the place of the `canvas` in the app. The list names the digest as
`host.ios.v1.worlds:<name>#<sha256>` or `host.macos.v1.worlds:<name>#<sha256>`.
The installed app refuses an update that adds or removes an element above a
`canvas`, or shows another world in one, with `canvas worlds, which only a new
binary can change`. Ship a new binary for it.

A binary from a build that did not record these names refuses an update that
lists them, and a binary that has a name refuses one that leaves it out. Ship a
new binary once to update such an app.

An iOS or Mac build also records these `app.json` settings in
`linked_capabilities` under `exact.module.v1.`, even for an app without a
native module:

- the keys in `host.ios.infoPlist` for iOS, or `host.macos.infoPlist` for
  macOS
- each `protocol_handlers` entry, unless its scheme is `http` or `https` or it
  sets `distribution_only: true`
- on iOS, `"audio"` in `host.ios.backgroundModes`

The installed app refuses an update whose list has a setting that its own
build did not record. An update can keep or drop a recorded setting. To add or
change one, ship a new binary.

## Check one pair of updates

Use this workflow when a release operator has supplied all of the following.

- `delivery.json` is the exact copy from the intended iOS, Android, Mac
  or Linux build. Verify its provenance separately.
- `prior/update.json` contains signed recovery metadata. For a first update
  use a signed snapshot of the embedded generation.
- `next/manifest.json` contains the proposed bundle manifest. Each generation
  has its own `blobs/<sha256>` files. Mobile manifests include `evolution.json`.
  Mac manifests keep the shipped schema version and include `plan.bin`,
  `vectors.bin` and any `app.ibc`.
  Linux manifests list `app.exact` alone for next launch and also include
  the build's unchanged `evolution.json` for live updates.

```sh
exact push --check --bootstrap delivery.json --recovery prior/update.json \
  --candidate next/manifest.json --json
```

Save `result.comparison` as `comparison`. Review the manifest identified
by `result.manifest_sha256` and `result.manifest_bytes`. Use that digest
as `approved_sha256` with [exact sign](#sign-an-update). Bring the resulting
`next/update.json` back to the staging machine.

```sh
exact push --stage --bootstrap delivery.json --recovery prior/update.json \
  --candidate next/update.json --expect "$comparison" --out stage --json
```

Use a fresh directory under an existing parent. Check the release identities
and the file receipts. The local result contains `stage/candidate.json` and
verified blobs. Neither command changes a live origin, verifies that a device
runs the named predecessor or tests recovery on hardware.

### Check expressions and style values for an iOS build

Keep the unsigned `.app`, its sibling `linked-expressions.json` and a
trusted copy of the release build receipt. Signing changes the executable
digest. For a Mac worker build, extract the unsigned app from its archive
or IPA and put the worker's top-level record beside the app.

Set `record_sha256` to the 64 hex digits in the build receipt's artifact
revision for `linked-expressions.json` (omit the `sha256:` prefix). For
a worker build, use `files["linked-expressions.json"].sha256` from the
verified `input.json`. Calculating the digest from the record you are
checking would let edits to the link record pass undetected.

Use the bundled bootstrap, which can differ from the source file.

```sh
exact push --check --ios-build "$record_sha256:App.app/App" \
  --bootstrap App.app/delivery.json --recovery prior/update.json \
  --candidate next/manifest.json --json
```

Run the check for each installed build. When the recorded keys match,
`result.ios_expressions.status` reads `checked` and `result.ios_styles.status`
reads `partial`. The check covers generated style cases and selected readers.
Other readers, including display scope and paint options, can still prevent
the app from opening the plan. Test the signed update on each build through
an isolated feed before rollout.

Pass the same option and bootstrap to `--stage`. For a local set, supply
the option to both `--check` and `--publish`. A missing key stops the
command before any route stages. Changing or dropping the record
invalidates approval. An unchanged publication retry acknowledges the
earlier check.

Use a version 2 record. A missing, mismatched or expression-only record
stops the command with `not checked`.
Dynamic world products and separate Canvas archives have no fixed record.
A build with [`"expressions": "any"`](#let-updates-use-new-expressions)
records the instructions and functions of its evaluator and the kinds of
element, attribute, event, command and declaration that the app uses.
`result.ios_kinds` reports the kinds. A new expression passes unless a
later version of Exact added the function.
Omitting the option skips the check and leaves the receipt unchanged.

The check counts missing expression uses and style bindings that need
a value or reader key absent from the record. Changing `padding-top` from
`env(safe-area-inset-top)` to `env(safe-area-inset-bottom)` can keep the
same expression bytes and still need a new style value. Reusing a text
expression for padding can require a computed length reader. The check also
catches a first `letter-spacing` without typography support, a computed
border width on an unlinked edge and changes to linked keyframe stops.
If the check reports `evaluator.body-unlinked` or `style.value-unlinked`,
ship a new binary or revert the edit. To avoid the first report in later
updates, [build the new binary for any expression](#let-updates-use-new-expressions).
Such a build can report `plan.kind-unlinked` for a first `input` or `if`.
The installed app refuses the same kinds.

Coverage excludes animation playback, runtime results of open style
expressions, layout admission, native providers, imported modules,
`app.ibc` execution, origin collection writes, other builds and Android.
Full `plan_decoding` stays `pending`.

## Show the release in the app

On iOS, macOS and Android, a build that bundles `delivery.json` checks for
updates after the first frame and applies a staged release on the next
launch without an app command.

On iOS, the installed host checks the staged plan before opening it.
If the host refuses the plan, it quarantines the release and tries the
last good release on the same launch. If that release is unavailable or
also fails the check, the app opens the embedded build.

The iOS host skips this check for apps that declare an `origin`
collection, use a Rust data crate (`data/Cargo.toml`) to draw a `canvas`
or run the engine off the main thread.

On iOS, a Check Now button can call `deliveryCheck()` with the same
configuration. Read `checkStatus`, `staged` and the running `seq`
through `exactDelivery()`.

On Android and Linux, `refusedReason` and `refusedSeq` tell the app
[why the device refused an update](../../modules/BUILTINS.md#read-the-apps-release).

Linux also supplies the version and build number. In live mode, a Linux
app can offer an update when `staged` is true and switch to it with
`deliveryActivate()`. That command has no effect on iOS, Android or
macOS. See [Read the app's release](../../modules/BUILTINS.md#read-the-apps-release)
for iOS and Linux examples.
