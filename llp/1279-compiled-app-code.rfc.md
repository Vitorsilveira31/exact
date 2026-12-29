# LLP 1279: How compiled app code is built, run and shared

**Type:** RFC
**Status:** Draft
**Systems:** App sources, the TypeScript carrier, grants, host services, platform builders, delivery, the web publisher
**Related:** LLP 1172 (P1, P3, P9, P11, P12, P15, P17, P18), LLP 1172.005 (E19, E20), LLP 1172.008.003 (D3), LLP 1172.010 (E11), LLP 1172.014 (E7), LLP 1172.026 (§3.2, §8), LLP 1177.010, LLP 1198.001 (D2), LLP 1208 (D1, D6), LLP 1208.001, LLP 1229 (D1, D2), LLP 1279.000
**Scope:** The foundations for app code in languages other than TypeScript: how it is compiled and run, how it exchanges data with Exact and TypeScript, and what an edit costs in time and disk. LLP 1279.000 says what such code can do. Implementer: the app-code lane. First consumer: `apps/caltrain`. Games and per-frame drawing stay as they are.

## Properties

| Id | Statement | Check | Status |
|---|---|---|---|
| `1279/native-in-a-release` | A release for a native host runs app code as machine code from its own compiler, except Kotlin and Java on Android and Python, and adds no WebAssembly interpreter (D2). | — | unmeasured |
| `1279/a-call-is-cheap` | On a phone, a direct call from TypeScript to a compiled function costs at most 1 µs more than the function itself (D1). | — | unmeasured |
| `1279/reads-in-place` | Native code reads a table or bytes that Exact holds at the address where they lie, and a row that TypeScript does not read makes no JavaScript object (D4). | — | unmeasured |
| `1279/edit-in-two-seconds` | Where D2 allows an edit without an install, an edit to one file of app code is on screen within 2 s of the save (D2, D5). | — | unmeasured |
| `1279/bounded-disk` | The build outputs for app code stay under one limit per person, whatever the number of apps and checkouts (D5). | — | unmeasured |
| `1279/one-suite` | A supported language passes the suite of LLP 1279.000 in a release on every native host and on the web, and every other difference between languages is in one table (D6). | — | unmeasured |

## Summary

- **App code is native,** at full speed, on iOS, Android, macOS, Windows and Linux. That is why an author
  chooses a compiled language (D2).
- **There is one small C interface,** and every language uses it. A source that waits takes events and
  returns work. A calculation is a plain function call (D1).
- **Tables and bytes are shared without copying.** They live in Exact, outside every language, and TypeScript and
  native code read them in place. Seven languages read one Ibex table this way in a trial (D4).
- **An edit restarts the app** at the same place with a new library. WebAssembly is for the web, and for an edit on an
  iPhone (D2).
- **Native code is not held to its grants.** Exact says so and does not try to prevent it (D3).
- **An author compiles their own code and no part of Exact,** and disk use has a limit (D5).
- **Fifteen languages are planned beside TypeScript.** Each has a way onto every native host. Python is the slow one, because it is
  interpreted (D6).

## Problem

Exact has two interfaces for Rust, with different abilities (LLP 1279.000). Adding abilities to
either would leave four questions open:

- **Trust.** `app.ts` cannot open a socket without a grant. Rust linked into the app can.
- **Iteration.** Seeing an edit to Rust on a phone takes a native build and an install.
- **Data.** Ibex can share tables and bytes with native code without copying. Exact has the format of those tables, in
  `js/value/src/slab.rs` and, for the web's collections, `store/collection-host/typed-slab.js`. No app code uses it.
- **Languages.** Each language could get its own binding, and each binding its own faults.

## Design

### D1. Sources are called in turns, and functions directly

| | A source | A function |
|---|---|---|
| Use | Requests, sign-in, files, sockets, state | A calculation on its arguments |
| Can wait, ask Exact for work, or use the app's state | Yes | No |
| Called from | Contract and `app.ts`, which waits for the answer | `app.ts`, which gets the answer at once |
| Runs on | A thread that Exact keeps for the library | The thread of its caller |
| Crosses as | A record in a batch | A typed C call that the build generates |

**A source is called in turns.** A turn gives the library a batch of events. The library runs until nothing in it
can go on, and returns a batch of work for Exact to do (LLP 1279.000 D3). The library exports one function, `exact_library_<name>`, which returns this table:

```c
typedef struct { const uint8_t *data; size_t length; } exact_bytes;
typedef struct { uint64_t handle; exact_bytes bytes; } exact_view;

typedef struct {
    exact_bytes records;
    const exact_view *views;
    size_t view_count;
} exact_batch;

typedef struct {
    uint64_t opening;               /* never used twice */
    void (*wake)(uint64_t opening); /* any thread, at any time */
} exact_host;

typedef struct {
    uint32_t version;   /* of this interface */
    uint32_t size;      /* of this struct */
    uint8_t shapes[32]; /* of the sources it answers, and their types */
    void *(*open)(const exact_host *host);
    int32_t (*turn)(void *app, const exact_batch *events, exact_batch *work);
    void (*release)(void *app);
    void (*close)(void *app);
} exact_library;
```

- **`records` is the batch,** in the plan's encoding. A record names a table or bytes by its place in `views`.
- **What lives how long.** `open` copies `host`, and returns `NULL` if it cannot start. The events are valid until `turn` returns. The work is valid until `release`, which Exact calls once after
  each turn that returned 0, also when it refuses the work. A turn that returned anything else leaves nothing to release.
- **One thread.** Exact makes all of these calls on one thread, which it keeps for this library in this session. It is not the main one, so slow app code never holds a frame.
- **`close` stops the threads that the app's code started and waits for them** before it returns. Exact frees what the library kept only after that.
- **`wake` takes a number and no pointer.** Exact ignores one that names a closed library, and drops a reply that was meant for it.
- **An app can link several libraries.** The build hides every symbol except the one function, as it does for Rust modules
  on Apple systems. Without this, two libraries that each contain a language's own runtime do not link. On Windows each library is a DLL. Each source belongs to one library (LLP 1172.026 §3.2), and the build refuses a name that two of them answer.
- **Exact refuses a library** whose version or shapes do not match the plan. An update of the screens that keeps the shapes is accepted.

**A function is called directly.** The build generates its C declaration and a typed import for `app.ts`. It takes records and
views. It returns a value of fixed size, or writes into memory that its caller gives it. It has no session and no way to call Exact, so it cannot enter the TypeScript that waits for it.
Two threads can call it at once, so it keeps nothing between calls. A number other than 0 as its result code becomes an exception in TypeScript.
The limit of 1 µs holds for a native library that is called without JNI or an interpreter. On the web the build puts the function in the worker of `app.ts`. A trusted browser source runs in
the page, so it calls a source instead. LLP 1172.026 §3.2 refuses direct calls between languages, and this is an exception to it.

*Settled by:* step 1, which times a function, a turn with one event and a turn with many. It then sets the limit for a turn.

### D2. Native, and a restart for an edit

| Build | How the code runs |
|---|---|
| Release, on every native host | The language's compiler makes a library, which is linked into the app. Kotlin and Java on Android run on the platform's runtime, and Python in its interpreter |
| Development on macOS, Windows, Linux, Android and the iOS simulator | The same compiler makes a library with a new file name. After an edit, the app's process restarts, loads it and opens the same URL with the state of its screens |
| Development on an iPhone or iPad | The native library when the app is installed. After an edit, an interpreter runs a WebAssembly file until the next install |
| Web | The browser runs a WebAssembly file, as today |

- **No library is replaced in a running process.** LLP 1229 D1 refuses that, and several languages could not do it: the runtimes of
  Go and C# cannot be unloaded. A restart needs neither.
- **The screens keep their state,** as after an edit to a Swift module (LLP 1172.010 E2). The library starts again. A build that fails leaves the
  running app as it is.
- **`exact dev` starts the new process,** except on an iPhone. On macOS it signs the library as it signs the app, because an app with a signing identity
  loads no other. The app deletes the older libraries as it starts.
- **A restart can be fast on a Mac.** A new process loaded a library that the system had not seen before in 47 to 165 ms (20 libraries of
  700 kB, started from a terminal). LLP 1172.010 records first launches of 39 to 104 s, so step 1 repeats this for an app that `exact dev` starts.
- **On Android** the new file is marked read-only before it is loaded, which
  [Android 17 requires](https://developer.android.com/about/versions/17/behavior-changes-17). Kotlin and Java are loaded as DEX files, which have had the same rule
  [since Android 14](https://developer.android.com/about/versions/14/behavior-changes-14).
- **On an iPhone** an app cannot load new machine code in the ordinary way. LLP 1229 D2 allows only a WebAssembly file here.
  An iPhone app cannot restart itself either, so it opens a new session in the same process, and the installed native library stays unused. The interpreter
  is part of the development app and never of a release. It has limits on memory and on instructions. `exact dev` builds the WebAssembly form when it installs the app, so that code
  which only compiles for 64 bits is refused then and not at the first edit.
- **Compiled code changes with a release.** An update can change the screens and `app.ts`. LLP 1172.014 E7 also lets an update contain Rust that is
  interpreted, and app code does not use that. An interpreter in every release would cost bytes in apps that never use it (P9), run a
  calculation up to 55 times slower, and need the approval of each store.
- **`"native-only": true`** in `app.json` is for code that needs threads, an operating system library or more than
  4 GiB. It has no web build, and an edit on an iPhone needs an install. The build says so.

These readings say what interpreting costs. An iPhone 18 Pro Max ran the work below in an interpreter (`wasmi` 2.0.5) and natively, with the same
answers. Each value is the median of 7 samples.

| Work | Interpreted, against native |
|---|---|
| Five of the queries of `apps/caltrain/data` | 9 to 16 times. The slowest took 0.07 ms |
| Hash of 4 MB | 2 times |
| Sort, image blur, words, orbits of five bodies | 9 to 11 times |
| Matrix product, `f32` | 55 times: 49 ms against 0.9 ms |

**On the web a library is a WebAssembly file of one of two kinds:**

- **Plain:** one 32-bit memory, and nothing that needs the browser's garbage collector. The interpreter on an iPhone runs this kind.
  - It exports the calls of D1, with offsets in its memory for pointers, and one more that reserves a place for Exact to write the events. Exact checks every
    offset that it gets back.
  - A view has no address. The library calls one import, which copies a range of a view into its memory.
  - The other imports are a fixed list of [WASI](https://wasi.dev/) functions: the time, random bytes, the console, yielding, leaving, and an empty set of arguments, variables and files. Exact
    implements them, and the publisher refuses any other. A small Go library asked for ten functions of this list, and a Zig library for none.
  - Some runtimes ask for the time and random bytes as they start. Without the grant they get fixed values, and app code gets the real ones only with a turn.
    Leaving ends the library.
- **Browser:** the kind that Kotlin and Java produce, which uses the browser's collector and a script that their compiler writes. It runs
  in a worker, only in a browser. Its batches and ranges of views are byte arrays, as they are for JNI on Android. The page pins its files by their contents, as for any other.

### D3. Native code is trusted

Machine code that is linked into an app can open a socket or read the memory of the process, whatever its
grants say. A manifest cannot prevent it, and Exact does not slow the code down to try.

| Code | What holds it to its grants | What Exact claims |
|---|---|---|
| `app.ts`, except a trusted browser source | The engine offers nothing without a grant | The grants list everything that it can reach |
| Compiled, native | Nothing | Exact checks what the code asks Exact to do. `exact check` says that the app contains native code |
| Compiled, plain WebAssembly | It can reach only the imports of D2 | The same as for `app.ts` |
| Compiled, browser WebAssembly | Nothing. Its script can use whatever its worker can | The same as for native code |

- **What the code asks of Exact is still checked,** by the policy in `grants/`, which does not depend on the engine. LLP 1279.000 D4 moves the code that applies it out of `js/ibex/`.
- **A library is one caller.** Its crates share its grants. TypeScript packages can differ, because the compiler
  binds a capability to each one, and a native library has no such step.
- **Exact copies a batch of work before it checks it,** and treats every length, id and handle in it as
  untrusted.
- **A memory fault in native code ends the app.** A Rust panic ends only the library, because the build lets it unwind and stops it at the interface, as it does for
  modules today. In WebAssembly every fault ends only the library, and a call that runs for 60 seconds does too (LLP 1172.008.003 D3). Exact cannot stop
  native code that never returns: that library answers nothing until the app restarts, and the rest of the app goes on.

### D4. Exact owns the data, and each language gets a view

No language holds a pointer into another's memory. Ibex moves its objects, WebAssembly has memory of
its own, and a browser page shares none with its workers unless its server
[isolates it](https://developer.mozilla.org/en-US/docs/Web/API/Window/crossOriginIsolated). Exact holds
shared data outside all of them.

| Data | TypeScript | Native code | WebAssembly |
|---|---|---|---|
| Arguments and small records | Objects, by position (LLP 1198.001 D2) | Copied in the batch | Copied in the batch |
| Tables of rows | A handle. Reading a row makes one object | Read in place | A copy of the range it asks for |
| Images, files and long replies | A handle, or a read-only array | Read in place | A copy of the range it asks for |

- **Sealing copies once.** A library fills rows in its own memory and returns them. Exact copies them once and gives back a handle. From then on
  nobody can change the table and everyone can read it.
- **Viewing.** A view holds the handle, the address and the length. The address is good until the turn or the direct call ends.
- **Keeping.** Code that needs the data for longer asks to keep it in the work of a turn. The next turn says whether Exact did. From then until the release, the
  address is good in native code on any thread of the library. Closing the library releases everything it kept.
- **Limits.** Kept bytes count toward one limit for each session.
- **The format** is version 1 of Ibex's table, as in `js/value/src/slab.rs`. A row has at most 64 fields: numbers, booleans and strings, any of which can be empty.
  A list or a record inside a row needs a second table, and bytes need a handle of their own.
- **Ordinary JavaScript objects and strings are not shared.** Ibex moves them, so they are converted. Put large data
  in a table or in bytes.

**A trial shows that native code in each language can read a table in place.** Ibex held 4,096 rows. TypeScript passed the table in a direct
call to the same function in seven languages, each built by its own compiler. The function added price times quantity over the active rows. The test
checked that each language received the original address and gave the right sum. The time is the median of 200 calls, as the
range over four runs on a busy Mac:

| Reader, called from TypeScript | Time |
|---|---|
| Rust, C++ | 1.7 to 2.2 µs |
| C | 2.0 to 2.9 µs |
| Swift | 3.9 to 4.3 µs |
| Laser S | 3.9 to 8.7 µs |
| Blood | 3.9 to 5.7 µs |
| Alien | 4.5 to 5.1 µs |
| TypeScript, making one object for each row and reading it | 141 to 160 µs |
| TypeScript, reading the table's bytes | 334 to 389 µs |

The call itself took 0.2 µs. A call for each batch is therefore cheap, and one for each row is not. The trial did not cover turns, strings,
phones or WebAssembly.

The other languages read the same rows when called from C, on the same Mac and without Ibex. C took 1.6 µs, Odin, Go, Java, Zig and C# 2.6 to 3.1 µs, and
MoonBit 5.6 µs, or 1.7 µs when its C is compiled with the runtime as one unit. Python took about 165 µs. Kotlin was in neither trial. In Ibex's own measurements on a Pixel, handing over
a finished table of 4,096 messages and reading 15 took 12.9 µs with Kotlin and 11.5 µs with Rust.

*Settled by:* a table of 4,096 messages made in Rust, of which TypeScript shows 15, on both phones. Count the bytes
copied and the objects made. Give the format up if the plan's encoding is as fast.

### D5. An edit compiles the app's code, and disk use has a limit

- **Exact comes compiled** (P18). An author's build contains their code, its dependencies and a small SDK.
  The SDK depends on no crate of the engine.
- **Development compiles only for the host in use.** WebAssembly is built when the web or an edit on an iPhone needs it.
- **Each checkout has its own build folder.** Two checkouts that share a live one can run each other's
  code. The outputs of dependencies come from the shared store of LLP 1172.010 E11, copied without
  using space where the file system can.
- **One limit covers everything:** the shared store, the build folders and the libraries that restarts leave behind. It is 10 GB
  at first. `caltrain` in Rust uses 0.4 to 0.6 GB for each target, so the limit holds about 20 such folders. Before a build, Exact reserves the room that it needs, by removing what was used
  longest ago. It never removes a folder in use, and says so when those alone pass the limit.
- **App code is compiled with line numbers and without other debug information.**

An incremental edit to `caltrain` on a Mac compiled to a native library in 0.9 to 1.0 s, and to an optimized WebAssembly file in 0.75 to 0.85 s. The
2 s of the property also contain the copy to the phone, the restart and the first frame, which step 1 measures.

### D6. Languages

TypeScript has no private way into Exact, and neither has Rust. **A language is supported when** a release in it passes the suite
of LLP 1279.000 on every native host and on the web. Until then `exact new` and the guide call it experimental, and the build
refuses a host that the language cannot reach.

For each language Exact generates the types and records from the app's plan, with one generator and a small template. A package
outside the engine makes it pleasant to use. The engine contains nothing about any language.

| Language | Built here as a native library | Web | An edit on an iPhone |
|---|---|---|---|
| Rust, C, C++ | macOS, iPhone, Android | Plain | Interpreted |
| Zig 0.15 | macOS, iPhone, Android | Plain | Interpreted |
| Odin, 2026-12 | macOS, iPhone, Android | Not tried | Not tried |
| [Blood](https://github.com/anomalyco/blood) 0.0.26 | macOS, iPhone, Android | Plain, from its documentation | Interpreted, not tried |
| Laser S | macOS. Its C compiled for the phones | Plain | Interpreted, not tried |
| [MoonBit](https://docs.moonbitlang.com/) 1.0.0-rc3 | macOS. Its C compiled for the phones | From its documentation | Not tried |
| [Alien](https://github.com/alienlang/alien) 0.1.1 | macOS, iPhone, Android, without its collector | From its documentation | Not tried |
| Swift | macOS, iPhone. Android needs the [SDK from swift.org](https://www.swift.org/blog/swift-6.3-released/) | Plain, with [its SDK](https://www.swift.org/documentation/articles/wasm-getting-started.html), not tried | Interpreted, not tried |
| Go 1.26 | macOS, iPhone, Android | Plain, 1.8 MB for an empty library | Interpreted, not tried |
| C# (.NET 10 Native AOT) | macOS, iPhone, Android, which [its maker calls experimental](https://learn.microsoft.com/en-us/dotnet/core/deploying/native-aot/) | Not tried | An install |
| Kotlin | Not built here. Its compiler covers iOS, macOS, Linux and Windows, and Android runs it on the platform's runtime | [Browser](https://kotlinlang.org/docs/wasm-faq.html) | An install |
| Java | macOS on its virtual machine, Android's runtime, and an iPhone by translation to Objective-C | Browser, not tried | An install |
| Python 3.14 | Ran on macOS as an embedded interpreter | Not tried | A new script, not tried |

- **Swift and Kotlin are for every host,** and not only for their own.
- **On Android, Kotlin and Java run on the platform's runtime,** and Exact calls them through JNI once for each turn. Kotlin's
  [own compiler for Android is deprecated](https://kotlinlang.org/docs/native-target-support.html).
- **Java needs a different tool for an iPhone.** [J2ObjC](https://github.com/google/j2objc) translated a small reader of the table, and it linked into an iPhone program of
  5.8 MB, which was not run. Its runtime had to be built from source, with one compiler check turned off. It counts references, so an author has to break
  cycles of objects, which it has [a tool to find](https://github.com/google/j2objc/blob/master/doc/man/cycle_finder.1). [MobiVM](https://github.com/MobiVM/robovm) compiles Java for iOS directly and was not tried.
- **Python is a convenience and not a fast language.** It took about 100 times as long as C. An app carries the interpreter, 8.3 MB on an iPhone, and the parts
  of the standard library that it uses. Python's makers give phones their [lowest level of support](https://peps.python.org/pep-0011/).
- **An app has at most one library with a large runtime** beside TypeScript: Go, C#, Kotlin, Java, Python, or Alien with its collector. Each brings a collector,
  threads and sometimes signal handlers. Two in one process were not tried, and some cannot link twice. The build refuses a second one.
- **Young languages change.** Name one version of the compiler of Blood, Laser S, Alien, Zig, Odin and MoonBit for each Exact release, and refuse others.

A calculation can also be written in `.ibx.ts`, which stays with LLP 1208.001 and waits for an app that needs it.

## Steps

This list covers both documents. Each step lands by itself, and its new pieces follow LLP 1177.010.

1. **Prove the risky parts first,** in Rust and C, linked into one app: a source that sends a write and waits for the reply, and a function that reads a table and returns
   records, on macOS, an iPhone, an Android phone and the web.
   - Measure the three calls of D1, and p50 and p95 from a save to the frame on each host, with the oldest phones that Exact supports.
   - Close a library while its thread reads kept data and calls `wake`. Run two sessions at once. End a library between a write and its reply.
   - Then do the same in Swift, and in Kotlin with JNI and the browser kind of WebAssembly, beside the engine's own handling of faults.
   - *Continue if* the direct call and the edit meet their properties and nothing loses or repeats a write. If one language does not fit, change the interface now.
2. **Rust for sources and actions.** The table and suite of LLP 1279.000 D1 for these rows, first for `app.ts` and then for Rust, on every host. HTTP leaves
   `js/ibex/`. *Continue if* the slow-server test passes and the app links no JavaScript engine.
3. **Tables:** the test of D4, inside Exact.
4. **Move `apps/caltrain`,** with its watch app (LLP 1126.002), its widget, and its answers fixed at build time. Its drawing stays as it is. Delete each old path after its replacement passes the tests that the old one had.
5. **The rest of the table:** secrets, files, timers, sockets, replies in parts, packages and streams. Build the chat acceptance
   app in Rust and measure it on a phone.
6. **The other languages,** each on its own. First those that need only the C header: C, C++, Zig, Odin, Blood and Laser S. Then Swift, Go, C#, Kotlin, MoonBit
   and Alien. Then Java and Python.
7. **Modules** move to the interface once it has everything that they use (LLP 1279.000 D8).

On acceptance, change these in the step that makes each untrue: LLP 1126.002 (the watch's provider), LLP 1172.005 E20, LLP 1172.008.003 D3 (imports on the web), LLP 1172.010 E2 (an edit to app code), LLP 1172.014 E7 (compiled app code in an update), LLP 1172.026 §3.2 and §8 (direct calls
and shared tables), LLP 1177.023 §5.1 and §5.2 (state and imports on the web), LLP 1185.002 D4, LLP 1260.000 and LLP 1271.008 D8 (the older interfaces), LLP 1208 D1, LLP 1229 D2, the entry on Rust data crates in `rules/DEFERRED.md`, and the authoring ladder in `AGENTS.md`. LLP 1229 D1 stays, and its
check learns the one place that loads a library at the start of a process.

## Alternatives

- **Ship WebAssembly in a release, translated to C.** The grants would then hold for all app code. The queries took 0.9 to 1.6
  times as long as native code on an iPhone and 0.5 to 1.0 times on a Pixel 10 Pro XL, and a matrix product 7.5 and 4.5 times. People choose
  a compiled language for speed. Reconsider it for code that an app's author does not trust.
- **Only turns, and no direct call.** One kind of call is simpler. A calculation inside a TypeScript app would then wait for a turn on another thread.
- **Pass functions of the host to the library,** such as `http_send`. This is the usual form of a C
  interface. It needs a rule for which thread may call what, and a second path for replies.
- **The [WebAssembly component model](https://component-model.bytecodealliance.org/).** It describes
  interfaces for many languages. It would add its own type
  language and adapters, and browsers need a translation step.
- **A process for each library.** Its isolation is stronger. An iOS app cannot start a process of its own.

## Decisions for the owner

1. **When is a language supported?** The recommendation is D6: when a release in it passes the whole suite on every host and on the web.
2. **Does compiled code change only with a release?** The recommendation is yes, until an app needs more.
