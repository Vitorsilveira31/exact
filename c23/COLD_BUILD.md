# Exact 3 builds from source

[First build](#first-build-of-hello) · [Switch apps](#switching-to-apple-tabs-after-hello) · [Repeat a C23 build](#rebuilding-the-same-c23-app) · [Disk usage](#disk-accounting) · [Local Notebook](#local-notebook-on-linux)

## First build of Hello

The experimental C23 path took less time and retained less disk space
on all three targets in this run. Much of the difference came from
building reusable tools. The upstream Rust CLI covers many platforms
and capabilities. The [C23 implementation](README.md) covers a subset.
These results compare two workflows on this revision. They cannot
isolate the effect of the programming language.

Times include compiling the Exact generators and packaging the original
Hello Contract for the selected platform. All sizes are in bytes.
[Download the measurements](measurements/cold.csv) or see the
[14-app Web comparison with prebuilt generators](PERFORMANCE.md).

| Platform | Build | Time | Retained on disk | Published | With source and dependencies |
| --- | --- | ---: | ---: | ---: | ---: |
| Web | C23 | 14.25 s | 311,296 | 286 | 381,579,264 |
| Web | Rust | 11 min 03.16 s | 3,055,136,768 | 572 | 4,125,900,800 |
| Linux | C23 | 22.27 s | 397,312 | 141,248 | 381,665,280 |
| Linux | Rust | 21 min 40.89 s | 4,296,790,016 | 9,921,662 | 5,402,693,632 |
| Android | C23 | 56.77 s | 4,763,648 | 594,442 | 386,031,616 |
| Android | Rust | 30 min 46.28 s | 6,163,283,968 | 6,783,444 | 7,234,048,000 |

### Where the time went

| Platform | Build | Common generator | Platform tools | App |
| --- | --- | ---: | ---: | ---: |
| Web | C23 | 13.664 s | — | 0.585 s |
| Web | Rust | 647.720 s | — | 15.435 s |
| Linux | C23 | 11.480 s | — | 10.787 s |
| Linux | Rust | 647.720 s | 652.652 s | 0.520 s |
| Android | C23 | 15.080 s | — | 41.686 s |
| Android | Rust | 647.720 s | 382.512 s | 816.045 s |

* The unoptimized Rust CLI took 647.72 s to build and left
  3,055,083,520 bytes on disk. Its executable measured 470,427,072
  logical bytes. The intermediate directory accounted for 2,589,519,872
  allocated bytes after excluding the hard link to that executable.
* The Web CLI reads and hashes its own executable to identify the
  [toolchain revision](../cli/src/build_why.rs) when the source revision
  is unset. That work, record keeping and reporting are included here.
  The previous Web experiment called the publisher directly. Both tests
  produced identical site files for Hello and Apple Tabs.
* On Linux, compiling the Rust GTK 4 presenter took 652.65 s. Once the
  CLI and presenter existed, packaging Hello took 0.52 s. The app
  contains a 9,921,200-byte executable and 462 bytes of data. The
  C23 path compiles a GTK 3 executable for each app.
* The Android comparison uses platform 36, Build Tools 37.0.0, JDK 21
  and NDK r28c for both builds. The [raw data](measurements/cold.csv)
  also include the C23 defaults on platform 35 with Build Tools 35.
  The C23 Hello APK had the same byte count in both runs.

## Switching to Apple Tabs after Hello

Time measures **additional work** after building Hello on that platform.
Disk usage counts what the workspace kept after both builds. C23
replaced the previous app output. Rust kept the two output directories.
The last column includes the shared inputs once. All sizes are in bytes.

| Platform | Build | Time | Retained on disk | Published | With source and dependencies |
| --- | --- | ---: | ---: | ---: | ---: |
| Web | C23 | 4.49 s | 421,888 | 59,379 | 381,689,856 |
| Web | Rust | 18.96 s | 3,055,333,376 | 138,629 | 4,126,097,408 |
| Linux | C23 | 13.97 s | 446,464 | 171,928 | 381,714,432 |
| Linux | Rust | 8 min 42.61 s | 4,563,955,712 | 11,227,330 | 5,669,859,328 |
| Android | C23 | 4.23 s | 4,866,048 | 614,922 | 386,134,016 |
| Android | Rust | 10 min 24.28 s | 6,477,643,776 | 10,797,588 | 7,548,407,808 |

| Platform | Build | Common generator | Platform tools | App |
| --- | --- | ---: | ---: | ---: |
| Web | C23 | Reused | — | 4.490 s |
| Web | Rust | Reused | — | 18.962 s |
| Linux | C23 | Reused | — | 13.970 s |
| Linux | Rust | Reused | 522.238 s | 0.368 s |
| Android | C23 | Reused | — | 4.234 s |
| Android | Rust | Reused | — | 624.283 s |

The Rust Linux CLI selected a different presenter for Apple Tabs
because it declares a network source. Compiling that presenter took
522.24 s. The following publication step took 0.37 s. The C23 Android
build reused the Java classes and signing key. This app switch is a
different workload from editing one app.

## Rebuilding the same C23 app

The [Apple Tabs measurements](measurements/repeat.csv) compare a clean
build with two kinds of repeat builds. The clean column includes compiling
the generator. The next two columns show medians of three runs each.

| Platform | Clean build | No changes | Edit one label |
| --- | ---: | ---: | ---: |
| Web | 12.69 s | 31.98 ms | 1.09 s |
| Linux | 13.78 s | 40.13 ms | 4.83 s |
| Android | 38.95 s | 46.27 ms | 3.73 s |

Each platform used a fresh directory. After the first build, each round
ran the same Make command twice. The first invocation had no edits. The
second followed a change to the Products label in a copy of
[Apple Tabs](../apps/apple-tabs/app.contract). The last edit restored
the original label. The app build used the same flags throughout,
including Android platform 36 and Build Tools 37.0.0.

The generator executable retained its modification time in all repeat
runs. Make still ran the generator to check the header. With no edits,
the header contents stayed the same and the final file kept both its
contents and modification time. Every label edit changed the header
and the output. C23 recompiled the app and runtime together. Android
also repackaged and signed the APK, reusing Java classes and the key.
These results apply to a Contract label edit. Changes to compiler
sources, flags or the platform host can trigger more work.

## What the first build includes

The source revision is `0320480bc3`. Each first-build total starts with
no compiled Exact tools or app outputs. The builds ran in sequence on a shared
Linux x86-64 host with a four-CPU quota and 16 GiB of memory. Each cold
timing is a single wall-clock observation. System load varied during
the run. Compiler toolchains, SDKs and dependency sources were already
available. Timing excludes downloads,
installation, source checkout and launching the app.

The first C23 build starts in a fresh source tree for each target.
For example, the following two commands measure the generator and Web
build separately. Substitute `linux` or `android` in a fresh tree to
measure the other platforms.

```sh
time make -C c23 build/contract
time make -C c23 web APP=../apps/hello/app.contract
du -sB1 c23/build
```

GCC 14.2 compiles the C23 generator with `-Os`. The Web target uses
Clang 19.0.1 with `-Oz` and Bun 1.4.5. Linux uses GCC with `-Os` and
GTK 3.24.49. Android uses Clang with `-Oz`, JDK 21 and NDK r28c.
The Android target compiles the Java sources, creates a debug key and
signs an arm64-v8a APK. For the matched SDK run, add
`SDK_PLATFORM=android-36 BUILD_TOOLS=37.0.0` to the Android command.

For the switch, repeat the second Make command with
`APP=../apps/apple-tabs/app.contract` in the same build directory.
The previous output can be overwritten. The comparison counts only the
additional time and the disk space left at the end. The six rows tagged
`original-cold` in the CSV contain independent C23 builds of both apps
with the default SDK. They include a fresh generator in every row.

The Rust CLI serves all three platforms. Its compilation time and disk
usage enter each standalone first-build total once. The CLI was built
once, then the platform-specific steps ran sequentially. The totals
are sums of measured steps. Do not add the rows to estimate building
multiple platforms in a single checkout.

The CLI uses Rust 1.100.1 with a dev profile configured for short
compile times, with dependency optimizations, debug info and incremental
compilation disabled. This differs from the release CLI produced by
`cargo install --locked --path cli`. These settings apply to the CLI
only. The following commands assume a fresh checkout with the required
targets, SDKs and dependencies installed. Use a separate shell for
these measurements so that the PATH and profile settings stay local.

```sh
export EXACT_ROOT="$PWD" CARGO_TARGET_DIR="$PWD/target"
export CARGO_BUILD_JOBS=4 CARGO_INCREMENTAL=0 CARGO_NET_OFFLINE=true
time cargo build --locked --offline -p exact-cli --bin exact \
  --config 'profile.dev.package."*".opt-level=0' \
  --config 'profile.dev.debug=0' \
  --config 'profile.dev.package.exact-num.opt-level=0' \
  --config 'profile.dev.package.exact-route.opt-level=0' \
  --config 'profile.dev.package.exact-forma.opt-level=0'
exact="$PWD/target/debug/exact"
time "$exact" --static-web build apps/hello --out "$PWD/dist/web-hello"
```

The Linux build uses the [GTK 4 presenter](../docs/site/pages/platforms/linux.md).
The CLI looks for it beside the executable. The symlink avoids counting
a copy of the presenter before packaging.

```sh
time cargo build --locked --offline --profile linux -p exact-linux \
  --bin exact-linux-desktop --features desktop
ln -s ../linux/exact-linux-desktop target/debug/exact-linux-desktop
(cd apps/hello && time "$exact" build linux --out "$EXACT_ROOT/dist/linux-hello")
```

For the second app, repeat the Web and Linux commands with
`apps/apple-tabs` and a separate output directory. Before publishing
Apple Tabs on Linux, build the presenter selected by
`exact build linux --plan --json`.

```sh
time cargo build --locked --offline --profile linux -p exact-linux \
  --bin exact-linux-reads --features reads
ln -s ../linux/exact-linux-reads target/debug/exact-linux-reads
```

The Android build uses the local APK path for an individual app.
The CLI calls [the upstream builder](../android/hybrid/build.sh),
which also compiles its own host tools, native library and Kotlin code.
The benchmark timed the builder's first Cargo invocation separately.
It kept a local Cargo wrapper on PATH for Android. That wrapper set
`CARGO_PROFILE_HOST_DEV_OPT_LEVEL=0` only for `--bins` invocations to
compile the build tools quickly. The ARM64 library kept the original
`host-dev` optimization. Both APKs used local test signing keys.
For Apple Tabs repeat only the app command with the new app path and
output directory.

```sh
export REAL_CARGO="$(command -v cargo)"
wrapper=$(mktemp -d)
cat > "$wrapper/cargo" <<'SH'
#!/bin/sh
for arg in "$@"; do
    if [ "$arg" = "--bins" ]; then
        export CARGO_PROFILE_HOST_DEV_OPT_LEVEL=0
    fi
done
exec "$REAL_CARGO" "$@"
SH
chmod 700 "$wrapper/cargo"
export PATH="$wrapper:$PATH"
time cargo build --offline --locked --profile host-dev --bins \
  -p exact-android-tool -p contract -p exact-core-link
(cd apps/hello && time "$exact" build android --profile app-drop --out "$EXACT_ROOT/dist/android-hello")
```

## Disk accounting

**Retained build space** counts allocated filesystem blocks after a
successful build using `du -sB1`. It includes the generator, compiler
products, local caches created by the build, intermediates and final
output. The runs isolated home, cache and temporary directories and
counted their growth. The Cargo registry and dependency checkouts were
prepared separately. Hard links count once. To keep the test within the
available disk quota, the CLI intermediates were removed after measuring
Web and Linux. The totals include the full measured CLI footprint for
Android as well. The result excludes deleted temporary files and disk
usage after installing the app on a device.

**Published bytes** count the logical lengths of the files to ship.
Web counts every site file, including error pages. Linux counts the
executable and any accompanying app data. Android counts the signed APK.
A published file already contributes to retained build space.
For the Rust totals, allocated bytes are deltas across the shared
checkout after each timed phase. Directory metadata can vary slightly
on another filesystem. The measurements include the retained output of
the CLI even when the output could be rebuilt or discarded later.

**Sources and dependencies** add the same 381,267,968-byte source tree
to both columns, including both implementations and excluding Git history.
The C23 builds needed no external package downloads for these examples.
Rust adds the selected Cargo archives and extracted packages plus the
local Ibex checkout with its Git data. The inventory uses the union of
normal and build dependencies from `cargo tree` for the relevant packages.
This is a local footprint estimate. An existing workspace can share these
files. It excludes the global Cargo index, unrelated packages and tools.

| Rust dependency inputs | Archive files | Extracted crates | Ibex checkout | Total |
| --- | ---: | ---: | ---: | ---: |
| CLI and Web | 34,607,104 | 204,722,176 | 450,166,784 | 689,496,064 |
| CLI and Linux | 38,162,432 | 236,306,432 | 450,166,784 | 724,635,648 |
| CLI and Android | 34,607,104 | 204,722,176 | 450,166,784 | 689,496,064 |

### Toolchains already installed

These are separate local measurements in decimal MB. They describe
selected installed components. SDK contents, shared system libraries
and package layout vary by machine. Adding all rows would double count
parts of the NDK.

| Component | MB | Scope |
| --- | ---: | --- |
| Rust compiler, Cargo, rustdoc and libraries | 713.63 | Includes the WebAssembly target |
| Rust standard library for Android | 152.82 | Additional ARM64 target |
| GCC, Make, binutils and selected development files | 147.95 | System tools also used by Rust builds |
| Clang, LLD and Clang headers | 210.98 | C23 Web, already part of the NDK here |
| Bun | 107.40 | C23 Web packaging |
| JDK and NDK | 2,439.17 | Both Android builds |
| Kotlin | 86.15 | Rust Android builder |

## Android APK contents

All four APKs passed signature verification. The DEX and ARM64 library
are stored uncompressed. The remaining bytes include manifest entries,
resources, alignment, signatures and, for Rust, the app plan.

| App | Build | DEX bytes | ARM64 library bytes | APK bytes |
| --- | --- | ---: | ---: | ---: |
| Hello | C23 | 537,924 | 46,648 | 594,442 |
| Hello | Rust | 2,879,920 | 3,894,104 | 6,783,444 |
| Apple Tabs | C23 | 537,924 | 67,168 | 614,922 |
| Apple Tabs | Rust | 2,921,272 | 7,857,432 | 10,797,588 |

The C23 [Android Makefile](android/Makefile) compiles all Java files
in the host directory for these two apps. The DEX alone accounts for
90.5% of the Hello APK. Selecting only the needed Java classes is a
possible size optimization. The Rust builder reported a change in
`android_child_order` and `back_fence` between the two apps and rebuilt
the ARM64 library. This makes switching apps more expensive than an edit
that reuses the same features.

## Where the time and bytes go

* The [14-app Web experiment](PERFORMANCE.md) used prebuilt generators.
  Its Rust driver called the publisher directly. C23 still compiled the
  runtime and app to Wasm and ran the [Web packager](web/shell.mjs).
  Hello generated a 7,076-byte intermediate Wasm even though its final
  HTML needs no Wasm.
* Apple Tabs embedded 33,829 bytes of Wasm as 45,108 bytes of Base64 in
  a 59,379-byte HTML file. The Rust publisher can emit separate pages
  and modules. Total site bytes and first-page traffic answer different
  questions.
* The C23 generator used 237,640 bytes and took a median of 10.14 s to
  compile across the six default builds. One extra build with `-O0` took
  1.19 s and produced a 319,840-byte generator. The resulting headers
  matched all six default headers byte for byte. This experiment changed
  only the generator. App optimization can stay enabled.

```sh
make -C c23 build/contract CFLAGS="-O0 -Wall -Wextra -std=c23"
make -C c23 web APP=../apps/apple-tabs/app.contract
```

Use a fresh build directory for this last experiment. Make can reuse
an existing generator when only its flags change.

## Local Notebook on Linux

A later run at `3704c75415` used the unchanged [local Notebook](../apps/notes/fixtures/local/app.contract)
with durable storage. Both outputs include the executable and any files
it needs alongside it. Both rely on system libraries. C23 uses GTK 3 and
the upstream Rust application uses GTK 4.

| Published files | Executable, bytes | App plan, bytes | Total bytes |
| --- | ---: | ---: | ---: |
| C23 | 232,264 | Embedded | 232,264 |
| Rust | 11,290,856 | 4,549 | 11,295,405 |

The C23 build started with an empty build directory. GCC 14.2 with
`-Os` took 17.60 s for the generator and 5.82 s for the application,
23.42 s in total. The directory retained 770,048 allocated bytes,
including the 512,056-byte generator, generated header, flags and binary.
An unchanged `make linux` took 0.044 s. That last timing only checks
whether the existing output is current.

The Rust build reused the Exact CLI. Building the collection presenter
and its dependencies in a fresh Cargo target directory on tmpfs took
13 min 36 s and occupied 1,282,125,824 bytes including intermediates.
With that presenter installed, the CLI reported 0.193 s to publish the
app. Repeating a publication with a prepared presenter is inexpensive.
These are separate single observations on a shared host. The Rust
measurement excludes building the CLI. Neither includes toolchain
installation, dependency sources, runtime data or app launch. Use the
[Hello measurements](#first-build-of-hello) for a comparison that
includes both generators.

To reproduce the stages, use a clean build directory for C23 and an
empty Cargo target directory for the presenter. Install the resulting
`exact-linux-origin` next to the matching Rust CLI before publishing.

```sh
time make -C c23 build/contract
time make -C c23 linux APP=../apps/notes/fixtures/local/app.contract
time make -C c23 linux APP=../apps/notes/fixtures/local/app.contract
du -sB1 c23/build
cargo build --locked --offline --profile linux --no-default-features \
  --package exact-linux --bin exact-linux-origin --features origin
out=$(mktemp -d)
(cd apps/notes/fixtures/local && exact build linux --out "$out")
wc -c c23/build/exact-linux "$out"/app-*/app "$out"/app-*/app.exact
```

See the [desktop checks](desktop/README.md#local-notebook) for how the
published programs were compared.
