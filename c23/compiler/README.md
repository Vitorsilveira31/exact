# Build Exact apps with C23

Run these commands from the workspace root. The C build has its own output
directories under `c23/build`. The existing workspace commands select Rust.
Paths passed as Make variables are relative to `c23/compiler`.

## Compiler and web publisher

Use a C23 Clang with `#embed`, Make and the system curl library. The compiler
links the Brotli sources under `c23/vendor`. Building the Markdown reader, editor and
the motion engine also needs a Clang with the WebAssembly target and
`wasm-ld`. Set `WASMCC` to that compiler if it differs from the host compiler.

For a local compilation cache, pass `CC_LAUNCHER=sccache` to Make. The
compiler disables direct mode so changes to files read by `#embed` enter
the cache key. The launcher is optional.

```sh
make -C c23/compiler -j4
c23/build/ported/compiler/exact-c build apps/forma-starter/app.contract --target ios -o c23/build/ported/bare.plan
c23/build/ported/compiler/exact-c plan ios apps/forma-starter/app.contract c23/build/ported/starter.plan
c23/build/ported/compiler/exact-c site --json apps/forma-starter/app.contract c23/build/ported/site/starter
```

`build` writes the standalone Contract plan for `ios`, `android` or `web`.
It rejects inputs that require a collection host. Use `plan` to prepare an
app for a specific host. It writes an encoded plan or a
collection envelope. For mobile, it selects native scroll views only when the
substitution preserves the engine and presenter findings. The host still has
to supply the features selected by the plan.

Use `check` to read a saved Contract or an editor buffer. Without a target,
the compiler checks the language and the hosts configured in the manifest.
`--strict` also checks preview admission and treats warnings as failures.
Use `test` to run Contract tests with the C engine. A test that needs an
unavailable host reports an incomplete result. Tests can supply replies
to module calls and exercise local `origin` collections ordered by key,
paged and projected reads, account partitions that keep sealed values, and
collections served over HTTP. The runner keeps each collection in memory
and delivers write confirmations when it processes pending events. The order
of those events can differ from the Rust runner's asynchronous write history.

```sh
c23/build/ported/compiler/exact-c check ios apps/forma-starter --json
c23/build/ported/compiler/exact-c check web --stdin --stdin-as apps/hello/app.contract --json < apps/hello/app.contract
c23/build/ported/compiler/exact-c test apps/notes --json
```

`site` publishes to a fresh directory. To rebuild the same destination,
use `--record` from the first build. This mode records the publication and
checks ownership and file contents before replacing it. Keep the receipt
beside the output directory. The compiler can also retain input sources under
the app's `.exact/web-sources`. Use `--json` to report file sizes, Brotli
sizes and the largest page. A routed site can include `routes.json` and
requires a host that serves those routes. Offline caching requires HTTPS
or a loopback origin.

Use the same executable as the publisher in the web tools. For example,
this command publishes an app directory and prints the build report.

```sh
c23/build/ported/compiler/exact-c --static-web build apps/hello --out c23/build/ported/site/hello --json
```

For Plant Life and Vector Swarm, enable the game workers when building
the publisher. Install the workspace dependencies pinned in `package.json`
including Bun 1.4.5 and Rolldown 1.4.0. Set `EXACT_GAME_BUN` to the Bun
executable if it is outside `PATH`. The publisher uses the game and web
modules in the checkout. Set `EXACT_GAME_ROOT` to locate them elsewhere.

```sh
make -C c23/compiler -j4 WEB_GAMES=1
export EXACT_TOOLCHAIN_ROOT="$PWD"
c23/build/ported/compiler/exact-c site-game --json apps/plant-life/app.contract c23/build/ported/site/plant-life
c23/build/ported/compiler/exact-c site-game --dev --json apps/vector-swarm/app.contract c23/build/ported/site/vector-swarm
```

The build compiles separate production and development workers from C23.
`--dev` includes the inspection hooks and the Plant Life appearance data.
Keep the Plant Life asset catalogue under the build directory available
until publication. Serve the output over HTTPS or on a loopback address
and use a browser with a hardware WebGPU adapter.

Set `web_routes.client_shell` to `true` for one HTML document with a
shared session script. This needs a stateful router rooted at `/`,
`render=client` on every route and a server that reads route patterns.
Use `web_routes.preserve_query_order` to keep query parameters in the
order supplied. List the shared names that accept numbered suffixes in
`web_routes.numbered_queries`.

The publisher emits HTML and scripts for supported interactive bindings,
forms, navigation, lists, timers, themes and HTTP data. Some apps require
additional packages, a surface module or an app data provider. A refusal
identifies a feature or input that the current build cannot publish.

For Canvas 2D, declare each app-local WebAssembly drawer in `web_drawers`
in `app.json`, with its `wasm` path and fixed `memory_pages`. The publisher
uses Node on `PATH` to validate the bytecode without running the module.
It checks the drawing layout against the Contract calls and publishes the
worker and its modules together under `drawers/`.

For static data, `web.url_states` lists the URLs to render and
`web.snapshots` maps GET URLs to response files inside the app. For example,
the products fixture publishes separate documents for each category.
Apps with a Rust data provider can use `EXACT_WEB_BAKE` to point to the
`exact-web-bake` executable. Build it with
`cargo build --locked --profile host-dev -p exact-web-bake`.

## Mobile build inputs

The build uses `exact-c select` to read the features of an encoded plan.
Each query produces one answer in argument order. For example, the
following command checks whether the host needs a clock and an image
loader.

```sh
c23/build/ported/compiler/exact-c select --has-clock --has-images c23/build/ported/starter.plan
```

The mobile targets generate launch requests and vector catalogues from
the plan. Event streams start in the running session and are omitted from
the launch requests. The iOS catalogue can include named icon templates.
The Android build also reads the package name and version and stages the
launcher icon from the manifest.

These targets build apps without an app bytecode runtime. Choose a
Contract entry that can run with the native providers of its host.
The scene compiler reads the schema tables and emits the Swift or Kotlin
bindings and C headers in the build directory.

## iOS

Use Xcode with the arm64 simulator SDK. The default deployment target is
iOS 17. The C compiler generates `Links.swift`, `Links.h`, `Bridge.h`,
`Moments.swift` and `Info.plist`. It prepares the icon and launch colour
catalogue for Xcode's `actool`. The profiles in `apple/profiles.mk` select
the Swift sources and flags. The build verifies the signature on the
staged bundle before replacing a previous product.

```sh
make -C c23/compiler -j4 ios-app APP=forma-starter
```

For a standalone Contract app without a named profile, the compiler reads
the plan and selects Swift sources and flags in `HostSources.mk` under the
build directory. Set `IOS_SOURCE` to the directory containing `app.json`
and `app.contract` when it is outside `apps/`. Use a separate `APP` name
for each product. SDK providers and games have their own profiles.

When an app uses local modules, the compiler emits the Swift bindings and
the module inventory. Make builds the providers from their Swift sources.
Frame uses the camera provider and clipboard adapter. Badge needs the
third-party framework directory in `IOS_VENDOR_PATH`.

To reproduce the SVG rasterizer used by the Rust publisher, set
`EXACT_RESVG` to the path of the resvg 0.51.0 executable. The compiler
disables system fonts and passes the drawing through standard input.
Without this setting, it uses AppKit, whose edge pixels can differ.

The signed bundle is under `c23/build/ported/ios-apps/forma-starter/`.
Use separate `OUT` directories to build different scene catalogues in
parallel. The standalone `ios-hello` target writes
`c23/build/ported/ios-host/Hello.app`.

To build for an arm64 iPhone with the same host bindings, keep the
device objects in a separate directory.

```sh
make -C c23/compiler -j4 ios-app APP=forma-starter OUT=../build/ios-arm64-product \
  IOS_SDK=iphoneos IOS_TARGET=arm64-apple-ios17.0
```

The local signature lets you check the bundle. Installation on a device
requires a provisioning profile and a matching signing identity.

Meter, Terminal, ChronoBounce, Vector Swarm and Plant Life build their
session and Metal backend from C23. Xcode's Metal toolchain compiles one
library per shader entry for the selected SDK. The build checks the WGSL
identities before packaging the Metal libraries. For comparison, set
`IOS_WORLD_OBJECT` to an existing world object for that app and SDK.
Plant Life needs Bun 1.4.5 to generate its source art. Set `IOS_WORLD_BUN`
to its executable when it is outside `PATH`.

To package a standalone SDK example, specify the source directory and the
SDK profile. The compiler selects the Swift providers from the plan.

```sh
make -C c23/compiler -j4 ios-app APP=maps-places IOS_PROFILE=sdk \
  IOS_SOURCE=../../modules/packages/maps/tests/places
```

The resident host can load Caltrain's six data sources and map drawer.
Build its library and plan separately with
`make -C c23/compiler OUT=../build/ios-caltrain-canvas ios-caltrain-lib`.
The standalone Apple release requires a bytecode provider for these sources.

## Android

Use JDK 21, the Kotlin compiler required by `android/hybrid/kotlin.sh`, the
Android SDK and an NDK with an arm64 API 29 toolchain. Set `ANDROID_SDK` or
`ANDROID_NDK` to select installations outside the default SDK directory.

```sh
make -C c23/compiler -j4 android-app APP=forma-starter
```

The Android build selects the Kotlin hybrid host from the app plan,
links `libexact_android.so` from C objects, signs the APK and runs the
hybrid verifier. The output is
`c23/build/android-port/apps/forma-starter/forma-starter.apk`.
The standalone `android-hello` target writes `c23/build/android-port/apk/Hello.apk`.
Set `ANDROID_BACK_TO_FIRST_TAB=1` to return to the first tab when Back
reaches the root of another tab.
The C compiler answers the host's feature queries, selects font stacks,
generates the game registry and checks the APK entry count before signing.
The C compiler also prepares native providers and signed update metadata.
It checks the packaged plan against the DEX classes, ELF libraries, resources,
provider inventory and manifest. It uses the SDK tools to check alignment
and signatures. For comparison, set `ANDROID_TOOL` to an existing Rust
`exact-android-tool` and `ANDROID_CORE_LINK` to an existing `exact-core-link`.

To test Notes against a local server, forward its port from the emulator
and replace the URL prefix for preload and runtime requests.

```sh
adb reverse tcp:43192 tcp:43192
make -C c23/compiler -j4 android-app APP=notes ANDROID_ALLOW_CLEARTEXT=1 \
  ANDROID_ORIGIN=https://notes.example=http://127.0.0.1:43192
```

This writes `c23/build/android-port/apps/notes/notes-local.apk`. The local
APK allows HTTP. The prefix replacement is optional and requires
`ANDROID_ALLOW_CLEARTEXT=1`. Release and Play builds reject these options.

ChronoBounce, Vector Swarm and Plant Life use C23 for the simulation,
the JNI host and the Vulkan backend in `libexact_surface.so`. The build
uses the NDK's `glslc` and SPIRV-Tools 2025.1. Set `EXACT_SPIRV_VAL` to
the absolute path of the validator. The APK verifier reads the packaged
shaders again and checks the interfaces against the source declarations.
Plant Life also needs the Bun version pinned in `game/GUIDE.md`.
Set `ANDROID_WORLD_BUN` to its executable when it is outside `PATH`.
Use `WORLD_C=0` to compare with the Rust game inside the C engine.
For a game that exports the interface in `android/world/product.h`, set
`WORLD_ARCHIVE` to its archive to link the C surface host.

Run `make -C c23/compiler -j4 android-caltrain-lib` to build the provider
for Caltrain's six data sources. The output is
`c23/build/android-port/profiles/caltrain/libexact_android.so`. This target
builds the library alone. It does not package the map or an APK.

## Signed updates

The optional delivery module uses a static libsodium build for the target
architecture. Set `SODIUM_PREFIX` to the directory containing `include/sodium.h`
and `lib/libsodium.a`. The default is `../build/delivery-sdk/<platform>/prefix`.
Keep the iOS simulator and device libraries separate.

```sh
make -C c23/compiler -j4 android-delivery OUT=../build/delivery-android
make -C c23/compiler -j4 PLATFORM=ios EXACT_DELIVERY=1 OUT=../build/delivery-ios
```

The Android target builds `libexact_delivery.so`. The iOS target includes
the delivery objects in `libexact.a`. A host linking the iOS archive must
also link libsodium. An app selects signed updates through its delivery
profile. The default build omits the module.

## Build dependencies

Both targets build the C23 scene generator with `HOST_CC`. It reads the
scene and kernel tables to produce the selected host layouts. The mobile
targets package and verify apps without launching them. Runtime behaviour
requires a separate test on the target platform.

The C mobile builds cover apps that run without `.ibc` bytecode.

## Verify comparisons

Run either opt-in comparison from the workspace root. `RUST_EXACT` must name
the prebuilt Rust executable; `C_EXACT` defaults to
`c23/build/ported/compiler/exact-c`. The comparison targets do not build
either `exact` executable.

```sh
make -C c23 compare-verify RUST_EXACT=/absolute/path/to/exact VERIFY_JOBS=3
make -C c23 compare-verify RUST_EXACT=/absolute/path/to/exact \
  VERIFY_CASE=hello/json
make -C c23 compare-verify-cli RUST_EXACT=/absolute/path/to/exact \
  VERIFY_CASE=a_handle_answers_at_once_and_wait_takes_the_receipt
```

`compare-verify` compares `exact verify` results on isolated fixture copies
and writes its JSON report under `c23/build/verify-conformance/`. It keeps
the raw output and compares exit codes, stdout and stderr after accounting
for elapsed times, periodic progress messages and replay checkpoint IDs.
`VERIFY_JOBS` sets the number of cases to run at once (default: one).
Each case runs Rust and C in sequence and removes its private copies when
both finish. The report keeps the original case order.
Fixtures with Cargo manifests require Python 3.11 or newer. Both copies get
private workspace manifests and lockfiles, with links to the other crates.
Set `EXACT_WEB_BAKE` to the absolute path of the Rust helper if it is installed
outside the Rust executable's directory. Only Rust receives this setting.

The CLI comparison reuses the `exact-session-verify` Rust integration harness against
both binaries. Without `TEST_HARNESS`, it locates the harness with Cargo using
offline, locked mode; this may compile the test harness but does not build or
run the Rust `exact` executable. Set `TEST_HARNESS` to reuse a prebuilt
harness. If the Rust CLI comes from another checkout, set `RUST_CHECKOUT`
to that checkout and use a harness built there. Both CLIs must build the
fixture carriers against the same `data/seam` as the harness.

`VERIFY_CASE` selects a fixture label for `compare-verify` or an exact test
name for `compare-verify-cli`, including an ignored test. Set `VERIFY_HOURLY=1`
to include all ignored CLI tests in a full run.

Debug fault cases require the local C compiler build and a debug Rust CLI
and harness. The runner links two instrumented translation units against the
local library in a temporary directory. Each case runs in its own harness
process so the test can choose when to start a session with a fault. A C
case passes only if the requested fault ran and the original assertions passed.
The three fault cases marked hourly also build their fixture carriers.

The CLI report shows each test's Rust and C status. `same/pass` means both
passed; `diverge` means their statuses differ; `both fail` means both failed;
`ignored` means both were ignored. `blocked` marks a case the C runner cannot
exercise, such as a debug fault with an external C executable. Any blocked
case in the selection makes the command fail.
