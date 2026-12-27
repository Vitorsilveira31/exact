# Exact 3 build times and output sizes

For the cost of compiling the generators, platform tools and app,
see [first builds and disk usage](COLD_BUILD.md). The same report
covers [rebuilding after an edit](COLD_BUILD.md#rebuilding-the-same-c23-app).

## Web comparison across 14 apps

The Rust publisher finished faster in 11 of the 14 original examples
with a [visual reference](COVERAGE.md#web-pixel-comparison). The default
C23 build finished faster in Shop, Process Identity and Foldroom
(`web-fixture`). Only Process Identity and Foldroom also took less space
with C23.

| Build | Median time per app | Median site | All 14 sites | All 14 with Brotli |
| --- | ---: | ---: | ---: | ---: |
| Rust | 319 ms | 35.5 kB | 1,678,532 B | 433,048 B |
| C23 default (`-Oz`) | 911 ms | 46.6 kB | 1,567,838 B | 381,639 B |
| C23 without Wasm optimization (`-O0`) | 303 ms | 112.4 kB | 2,895,818 B | 889,354 B |

The default C23 build produced smaller sites in **6 of 14** cases.
Together they used 6.6% less space than Rust, or 11.9% less after
Brotli compression. Foldroom alone saved 166,622 bytes before compression.
The other 13 sites together used **4.3% more** space with C23.

For short edit cycles, `WASM_OPT=-O0` reduced build time for all 14 apps
compared with `-Oz` and finished faster than Rust in 8. The sites together
grew 84.7% over `-Oz`. The 84 screenshot pairs cover the default C23 build
only.

### Build time per app in milliseconds

| App | Rust | C23 -Oz | C23 -O0 |
| --- | ---: | ---: | ---: |
| apple-alerts | 209.44 | 785.60 | 241.54 |
| apple-appearance | 390.97 | 742.09 | 319.01 |
| apple-list | 245.94 | 873.32 | 220.34 |
| apple-tabs | 778.76 | 948.48 | 511.65 |
| apple-vectors | 176.04 | 564.39 | 305.34 |
| forma-starter | 102.41 | 555.01 | 244.71 |
| hello | 45.42 | 331.28 | 297.93 |
| notes | 502.82 | 1,000.07 | 300.57 |
| process-identity | 961.02 | 494.41 | 272.56 |
| shop | 8,886.57 | 5,195.89 | 1,934.36 |
| stocktake | 1,011.99 | 1,151.35 | 351.04 |
| studio | 168.15 | 1,533.57 | 458.20 |
| tier2-text | 246.87 | 958.72 | 289.39 |
| web-fixture | 4,767.54 | 2,331.34 | 547.03 |

### Published files per app in bytes

| App | Rust | C23 -Oz | C23 -O0 |
| --- | ---: | ---: | ---: |
| apple-alerts | 28,551 | 41,753 | 92,693 |
| apple-appearance | 44,734 | 48,439 | 112,139 |
| apple-list | 33,768 | 44,786 | 112,702 |
| apple-tabs | 138,629 | 59,379 | 140,387 |
| apple-vectors | 13,851 | 43,176 | 82,872 |
| forma-starter | 14,581 | 32,593 | 75,673 |
| hello | 572 | 286 | 286 |
| notes | 98,150 | 75,377 | 162,793 |
| process-identity | 36,734 | 32,125 | 75,385 |
| shop | 393,855 | 445,228 | 904,832 |
| stocktake | 449,646 | 413,866 | 485,042 |
| studio | 34,197 | 78,314 | 201,514 |
| tier2-text | 16,517 | 44,391 | 84,291 |
| web-fixture | 374,747 | 208,125 | 365,209 |

Site size counts every file in the output directory, including routes,
assets and error pages. Interactive C23 apps embed Wasm and the browser
adapter in a single HTML file. The Rust publisher can split them across
files. For example, both Hello builds have a 286-byte `index.html` and
Rust also ships a 286-byte `404.html`. Initial network traffic depends
on what the browser requests. One kB is 1,000 bytes.

### How to read the measurements

[All 168 Web builds](measurements/web.csv) include wall time, child
process CPU time, file count, total bytes, root `index.html` bytes and
the sum of the individually compressed file sizes. Round 0 warmed up
each app and build mode. The tables use the median wall time of rounds
1 through 3 per app, then the median across 14 apps. Each mode produced
the same files across its four runs. Compression ran separately in
Node.js 24.22.3 at Brotli quality 11.

The builds used revision `de39b776cc` on a shared Linux host with a
four-CPU quota. Each run started a new process and wrote to a fresh
output directory. The default C23 and Rust builds alternated order
across apps and rounds. The `-O0` runs followed in a separate batch.
The times exclude dependency installation, building the two generators
and running the published apps. Host load can affect the results.

* C23 used a prebuilt Contract compiler (GCC 14.2, `-Os`). Each timed
  Make invocation generated the header, rebuilt Wasm with Clang 19.0.1
  and packaged the page with Bun 1.4.5.
* Rust used a prebuilt driver (Rust 1.100.1, unoptimized dev profile)
  calling `exact_static_web::build_unmeasured` with `development: false`
  and `fragment: None`. This measures production output without the
  full CLI startup. The test copy of `tier2-text` included a minimal
  `app.json` with the name and identifier required by the publisher.
  Both paths used the original `app.contract` for each app.

To force a C23 app rebuild from the repository root after
[setup](README.md#build-an-app), run one command at a time.

```sh
time make -C c23 -W exact.c web APP=../apps/shop/app.contract
time make -C c23 -W exact.c web APP=../apps/shop/app.contract WASM_OPT=-O0
```

Measure `c23/build/web/index.html` after each command. The next build
replaces that file. The installed Rust CLI can publish the same example
with `exact --static-web build apps/shop --out dist-rust`. Timing this
command includes the extra CLI work.

## C23 package across 39 apps

[Per-app times, byte counts and revisions](measurements/package.csv)
cover all 39 original examples outside the three game HUDs. Each
platform has one observation per app. The medians below come from
this earlier packaging run under load. Use the 14-app experiment
above for a direct comparison with Rust. Linux and Android lack
equivalent Rust measurements.

| Platform | Median build | Median file | All 39 files |
| --- | ---: | ---: | ---: |
| Web HTML | 2.701 s | 56,186 B | 9,051,778 B |
| Linux x86-64 executable | 10.629 s | 133,744 B | 9,618,896 B |
| Android arm64-v8a debug APK | 8.969 s | 598,538 B | 28,577,731 B |

The package used `ef2aa62b` for 37 apps and `486a1727` for Caltrain
and Duo Lab. Both revisions predate the Web tab changes. Builds used
sample data and reused the compiler, Java build products and debug
signing key where available. The headless step has its own timing
column. Each platform time covers that target alone.

Web used `-Oz`. Linux used `-Os` with stripped symbols and system
libraries. Android used `-Oz` except for Duo Lab (`-O0`). File sizes
exclude SDKs, caches, external libraries and space used after installation.
