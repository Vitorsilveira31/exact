use super::*;
#[cfg(target_os = "macos")]
use crate::strings;
use exact_module_schema::local;
use module::{Context, Fields, Json, Service};
use std::{
    ffi::c_void,
    sync::{
        mpsc::{channel, Receiver, Sender},
        Mutex,
    },
};
use worker::{Reply, Worker};

#[path = "../../../../../modules/rust-runtime/json.rs"]
mod json;
#[allow(dead_code)]
#[path = "../../../../../modules/rust-runtime/module.rs"]
mod module;
#[path = "../../../../native-views/module_worker.rs"]
mod worker;

type Answered = (u32, String);

unsafe extern "C" fn answer(owner: *mut c_void, status: u32, bytes: *const u8, length: usize) {
    let sender = unsafe { Box::from_raw(owner.cast::<Sender<Answered>>()) };
    let text = unsafe { std::slice::from_raw_parts(bytes, length) };
    let _ = sender.send((status, String::from_utf8(text.to_vec()).unwrap()));
}

fn send(worker: &Worker, ticket: u64, operation: &str, fields: &str) -> Receiver<Answered> {
    let (sender, receiver) = channel();
    let owner = Box::into_raw(Box::new(sender)).cast();
    let reply = unsafe { Reply::new(owner, answer) };
    worker.call(ticket, operation.into(), fields.into(), reply);
    receiver
}

/// Tells the test that "wait" began. The provider then keeps it, so the test hears its end too.
static STARTED: Mutex<Option<Sender<()>>> = Mutex::new(None);

#[derive(Default)]
struct Provider {
    calls: u32,
    started: Option<Sender<()>>,
}

impl Service for Provider {
    fn invoke(
        &mut self,
        context: &Context,
        operation: &str,
        fields: &Fields,
    ) -> Result<Json, String> {
        self.calls += 1;
        match operation {
            "count" => Ok(f64::from(self.calls).into()),
            "echo" => {
                let label = fields.get("label").cloned().unwrap_or(Json::Null);
                let folder = context.data_dir()?.display().to_string();
                Ok(Json::Object(Fields::from([
                    ("label".into(), label),
                    ("folder".into(), folder.into()),
                ])))
            }
            "wait" => {
                let started = STARTED.lock().unwrap().take().unwrap();
                started.send(()).unwrap();
                self.started = Some(started);
                while !context.cancelled() {
                    std::thread::yield_now();
                }
                Err("stopped".into())
            }
            "list" => Ok(vec![Some(self.calls.to_string()), None].into()),
            "infinite" => Ok(f64::INFINITY.into()),
            "later" => {
                let caller = std::thread::current().id();
                context.later(move |cancelled| {
                    let moved = std::thread::current().id() != caller;
                    Ok((!cancelled() && moved == cfg!(target_os = "macos")).into())
                })
            }
            "later panic" => context.later(|_| panic!("a call's bug")),
            "panic" => panic!("a provider's bug"),
            other => Err(format!("no {other}")),
        }
    }
}

#[test]
fn a_provider_keeps_its_state_and_answers_in_order() {
    let worker = Worker::open::<Provider>("/data/modules/meter".into());
    let other = Worker::open::<Provider>("/data/modules/meter".into());
    let calls: Vec<_> = (1..=3).map(|n| send(&worker, n, "count", "{}")).collect();
    let answers: Vec<_> = calls.iter().map(|call| call.recv().unwrap().1).collect();
    assert_eq!(answers, ["1", "2", "3"]);
    assert_eq!(send(&other, 1, "count", "{}").recv().unwrap().1, "1");
    let echo = send(
        &worker,
        4,
        "echo",
        r#" { "label" : "a\"\\\n\u00e9\ud83d\ude00é" , "n":-1.5e3, "b":true } "#,
    );
    assert_eq!(
        echo.recv().unwrap(),
        (
            worker::ANSWERED,
            r#"{"folder":"/data/modules/meter","label":"a\"\\\u000aé😀é"}"#.into()
        )
    );
    assert_eq!(
        send(&worker, 5, "erase", "{}").recv().unwrap(),
        (worker::REFUSED, "no erase".into())
    );
    let list = send(&worker, 5, "list", "{}").recv().unwrap().1;
    assert_eq!(list, r#"["6",null]"#);
    for (operation, fields, reason) in [
        ("count", "{", "invalid module arguments"),
        (
            "echo",
            r#"{"label":"\ud83d\ue000"}"#,
            "invalid module arguments",
        ),
        ("infinite", "{}", "invalid number in the result"),
    ] {
        let refused = send(&worker, 6, operation, fields).recv().unwrap();
        assert_eq!(refused, (worker::REFUSED, reason.into()));
    }
    let absent = send(&worker, 7, "echo", "{}").recv().unwrap().1;
    assert!(absent.ends_with(r#""label":null}"#), "{absent}");
}

#[test]
fn cancelled_calls_stop_and_a_dropped_worker_finishes_the_rest() {
    let worker = Worker::open::<Provider>(PathBuf::new());
    let (sender, started) = channel();
    *STARTED.lock().unwrap() = Some(sender);
    let running = send(&worker, 1, "wait", "{}");
    started.recv().unwrap();
    let waiting: Vec<_> = (2..=100).map(|n| send(&worker, n, "count", "{}")).collect();
    let last = send(&worker, 101, "count", "{}");
    // Cancel the running call last, or the next one could start before its own cancel.
    (1..=100).rev().for_each(|ticket| worker.cancel(ticket));
    drop(worker);
    assert_eq!(running.recv().unwrap(), (worker::REFUSED, "stopped".into()));
    for call in waiting {
        assert_eq!(
            call.recv().unwrap(),
            (worker::REFUSED, "provider retired".into())
        );
    }
    assert_eq!(last.recv().unwrap(), (worker::ANSWERED, "2".into()));
    assert!(started.recv().is_err());
}

#[test]
fn only_a_panic_outside_later_retires_the_provider() {
    let worker = Worker::open::<Provider>(PathBuf::new());
    let failed = send(&worker, 1, "later panic", "{}").recv().unwrap();
    assert_eq!(failed, (worker::REFUSED, "provider panicked".into()));
    assert_eq!(
        send(&worker, 2, "later", "{}").recv().unwrap(),
        (worker::ANSWERED, "true".into())
    );
    let panicked = send(&worker, 3, "panic", "{}").recv().unwrap();
    assert_eq!(panicked, (worker::REFUSED, "provider panicked".into()));
    let later = send(&worker, 4, "count", "{}").recv().unwrap();
    assert_eq!(later, (worker::REFUSED, "provider retired".into()));
}

/// An app with one Rust module, `local/<name>`, whose operations read a label and a page.
fn library(app: &Path, name: &str, provider: &str) -> Library {
    library_with_streams(app, name, provider, false)
}

fn library_with_streams(app: &Path, name: &str, provider: &str, streams: bool) -> Library {
    let dir = app.join("modules").join(name);
    // The generated code must not need the two names that these records take.
    let declaration = "type Default = { id: string, note: string? }
type From = { id: string }
type Page = { title: string, rows: Default[], best: From? }
type Strip = { rows: bytes[], mask: bytes? }
type Photo = { pixels: bytes, strips: Strip[] }
module:
  async read(label: string) -> string
  read page(title: string) -> Page
  async reverse(photo: bytes) -> Photo
";
    let manifest = format!(
        r#"{{"app":{{"name":"Meter","id":"org.example.meter"}},"packages":["local/{name}"]}}"#
    );
    fs::create_dir_all(dir.join("rust")).unwrap();
    fs::write(app.join("app.json"), manifest).unwrap();
    fs::copy(
        crate::root().join("rust-toolchain.toml"),
        app.join("rust-toolchain.toml"),
    )
    .unwrap();
    let mut declaration = declaration.to_owned();
    if streams {
        declaration.push_str("  stream samples(mode: string): number lossless(2)\n  stream live(path: string): number latest-value\n  stream newest: number latest-value\n  stream recent: number loss-tolerant(2)\n");
    }
    fs::write(dir.join("module.contract"), declaration).unwrap();
    fs::write(dir.join("rust/lib.rs"), provider).unwrap();
    let schema = local::interface(app, &format!("local/{name}")).unwrap();
    let inputs = local::rust::inputs(&dir).unwrap();
    Library::new(&schema, Target::Ios, dir.join("rust"), inputs, &[]).unwrap()
}

#[test]
fn an_unsupported_declaration_points_to_a_swift_provider_of_the_host() {
    let app = tempfile::tempdir().unwrap();
    library(app.path(), "meter", "");
    let module = app.path().join("modules/meter");
    fs::write(
        module.join("module.contract"),
        "module:\n  value readings: string\n",
    )
    .unwrap();
    let schema = local::interface(app.path(), "local/meter").unwrap();
    for (host, folder) in [(Target::Ios, "ios/"), (Target::Macos, "macos/")] {
        let Err(error) = Library::new(&schema, host, module.join("rust"), BTreeSet::new(), &[])
        else {
            panic!("a Rust provider accepted a published value");
        };
        for part in ["published values", "local/meter", "Swift", folder] {
            assert!(error.contains(part), "{error}");
        }
    }
}

const PROVIDER: &str = r#"
use super::api::{Context, Default, Operations, Page, PageArgs, Photo, ReadArgs, ReverseArgs, Strip};

#[derive(Default)]
pub struct Provider;

impl Operations for Provider {
    fn read(&mut self, context: &Context, args: ReadArgs) -> Result<String, String> {
        assert!(option_env!("EXACT_PROVIDER_VALUE").is_none());
        if args.label == "folder" {
            return Ok(context.data_dir()?.display().to_string());
        }
        if args.label == "wait" {
            while !context.cancelled() {
                std::thread::yield_now();
            }
            return Err("stopped".into());
        }
        assert_ne!(args.label, "panic");
        let setting = option_env!("EXACT_TEST_RUST_PROVIDERS").unwrap_or_default();
        Ok(format!("NAME: {}{setting}", args.label))
    }

    fn page(&mut self, _: &Context, args: PageArgs) -> Result<Page, String> {
        let row = |id: &str, note: Option<&str>| {
            Default { id: id.into(), note: note.map(Into::into) }
        };
        let rows = vec![row("a", None), row("b", Some("new"))];
        Ok(Page { title: args.title, rows, best: None })
    }

    fn reverse(&mut self, _: &Context, args: ReverseArgs) -> Result<Photo, String> {
        let mut pixels = args.photo;
        pixels.reverse();
        let rows = vec![vec![], pixels.iter().copied().take(2).collect()];
        let strips = vec![
            Strip { rows, mask: None },
            Strip { rows: vec![], mask: Some(vec![]) },
        ];
        Ok(Photo { pixels, strips })
    }
}
"#;

#[cfg(target_os = "macos")]
fn streaming_provider() -> String {
    PROVIDER.replace("pub struct Provider;", "pub struct Provider { active: Option<Sender<f64>> }")
        .replace("impl Operations for Provider {", r#"
use super::api::{Sender, SamplesArgs, LiveArgs, NewestArgs, RecentArgs};
impl Operations for Provider {
    fn samples(&mut self, _: &Context, args: SamplesArgs, sender: Sender<f64>) -> Result<(), String> {
        match args.mode.as_str() {
            "invalid" => {
                let (closed, hook) = std::sync::mpsc::channel();
                sender.on_close(move || closed.send(()).unwrap());
                sender.send(f64::NAN)?;
                let _ = sender.send(2.);
                hook.recv_timeout(std::time::Duration::from_secs(30)).unwrap();
                assert!(sender.closed() && sender.send(3.).is_err());
            }
            "empty" => return Ok(()),
            "fail" => return Err("offline".into()),
            "panic" => {
                std::thread::spawn(move || {
                    sender.send(7.).unwrap();
                    panic!("sender stopped");
                });
            }
            "burst" => for i in 1..=10 { sender.send(i as f64)?; },
            _ => {
                let (closed, hook) = std::sync::mpsc::channel();
                let waiting = format!("{}.waiting", args.mode);
                sender.on_close(move || {
                    unsafe extern "C" { fn pthread_main_np() -> i32; }
                    // SAFETY: Darwin accepts this query on any thread.
                    assert_eq!(unsafe { pthread_main_np() }, 0);
                    std::fs::write(&waiting, "").unwrap();
                    while std::path::Path::new(&waiting).exists() {
                        std::thread::sleep(std::time::Duration::from_millis(50));
                    }
                    closed.send(()).unwrap();
                });
                std::thread::spawn(move || {
                    while sender.send(1.).is_ok() {}
                    hook.recv().unwrap();
                    assert!(sender.closed());
                    std::fs::write(args.mode, "closed").unwrap();
                });
            }
        }
        Ok(())
    }

    fn live(&mut self, _: &Context, args: LiveArgs, sender: Sender<f64>) -> Result<(), String> {
        sender.on_close(move || {
            std::fs::File::create(&args.path).unwrap().sync_all().unwrap();
            std::fs::write(args.path, "closed").unwrap();
        });
        sender.send(1.)?;
        self.active = Some(sender);
        Ok(())
    }

    fn newest(&mut self, _: &Context, _: NewestArgs, sender: Sender<f64>) -> Result<(), String> {
        for i in 1..=10 { sender.send(i as f64)?; }
        Ok(())
    }

    fn recent(&mut self, _: &Context, _: RecentArgs, sender: Sender<f64>) -> Result<(), String> {
        for i in 1..=10 { sender.send(i as f64)?; }
        Ok(())
    }
"#)
}

#[cfg(target_os = "macos")]
const HOST: &str = r#"
#include "calls.h"
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <string.h>
int cpp(void);
int objc(void);
static void reply(void *done, uint32_t status, const uint8_t *text, size_t length) {
  printf("%u %.*s\n", status, (int)length, text);
  dispatch_semaphore_signal(done);
}
typedef struct exact_module_worker Worker;
static void call(void (*call)(Worker *, uint64_t, const uint8_t *, size_t, const uint8_t *, size_t,
                              void *, void (*)(void *, uint32_t, const uint8_t *, size_t)),
                 Worker *worker, const char *name, const char *fields) {
  dispatch_semaphore_t done = dispatch_semaphore_create(0);
  call(worker, 1, (const uint8_t *)name, strlen(name), (const uint8_t *)fields, strlen(fields),
       done, reply);
  dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
}
int main(void) {
  Worker *first = exact_module_LocalFirst_open(NULL, 0);
  Worker *second = exact_module_LocalSecond_open(NULL, 0);
  struct exact_reader *recent = exact_module_LocalFirst_start(first, 2, (void *)"recent", 6, (void *)"{}", 2, 2, false);
  struct exact_reader *newest = exact_module_LocalFirst_start(first, 3, (void *)"newest", 6, (void *)"{}", 2, 1, false);
  // The read runs after both bursts, before the first value is taken.
  call(exact_module_LocalFirst_call, first, "read", "{\"label\":\"a\"}");
  dispatch_semaphore_t done = dispatch_semaphore_create(0);
  for (int i = 0; i < 3; ++i) {
    exact_module_LocalFirst_next(i < 2 ? recent : newest, done, reply);
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
  }
  // A bad number ends the reader even without Swift stopping it.
  const char *fields = "{\"mode\":\"invalid\"}";
  struct exact_reader *invalid = exact_module_LocalFirst_start(
      first, 4, (void *)"samples", 7, (void *)fields, strlen(fields), 2, true);
  for (int i = 0; i < 2; ++i) {
    exact_module_LocalFirst_next(invalid, done, reply);
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
  }
  exact_module_LocalFirst_free(invalid);
  exact_module_LocalFirst_free(recent);
  exact_module_LocalFirst_free(newest);
  call(exact_module_LocalSecond_call, second, "read", "{\"label\":\"b\"}");
  call(exact_module_LocalSecond_call, second, "read", "{\"label\":\"panic\"}");
  call(exact_module_LocalFirst_call, first, "page", "{\"title\":\"c\"}");
  call(exact_module_LocalFirst_call, first, "reverse", "{\"photo\":\"AAH/\"}");
  call(exact_module_LocalFirst_call, first, "reverse", "{\"photo\":\"\"}");
  // Another base64 form of one zero byte.
  call(exact_module_LocalFirst_call, first, "reverse", "{\"photo\":\"AB==\"}");
  call(exact_module_LocalFirst_call, first, "read", "{\"label\":\"panic\"}");
  exact_module_LocalFirst_close(first);
  exact_module_LocalSecond_close(second);
  printf("%d %d\n", cpp(), objc());
}
"#;

#[cfg(target_os = "macos")]
#[test]
fn rust_providers_join_an_app_with_other_unwinders() {
    const CHILD: &str = "EXACT_TEST_RUST_PROVIDERS";
    if std::env::var_os(CHILD).is_none() {
        // An assertion in a downloaded crate must not reveal a custom Cargo cache.
        let cache = tempfile::tempdir().unwrap();
        let cache_path = cache.path().canonicalize().unwrap();
        let config = format!(
            "[source.crates-io]\nreplace-with = 'offline'\n[source.offline]\ndirectory = {:?}\n",
            cache_path.join("registry/src/cache")
        );
        write(
            &cache_path,
            &[
                ("config.toml", &config),
                ("registry/src/cache/labels/Cargo.toml", &package("labels")),
                (
                    "registry/src/cache/labels/.cargo-checksum.json",
                    r#"{"files":{}}"#,
                ),
                (
                    "registry/src/cache/labels/src/lib.rs",
                    "pub fn check(s: &str) { assert!(!s.is_empty()); }",
                ),
            ],
        );
        // A provider sees settings from the app’s configuration and no shell override.
        let output = std::process::Command::new(std::env::current_exe().unwrap())
            .arg("rust_providers_join_an_app_with_other_unwinders")
            .env("CARGO_HOME", cache.path())
            .env(CHILD, " from the developer")
            .env("EXACT_PROVIDER_VALUE", "17")
            .output()
            .unwrap();
        let log = String::from_utf8_lossy(&output.stdout);
        assert!(output.status.success() && log.contains("1 passed"), "{log}");
        return;
    }
    let app = tempfile::tempdir().unwrap();
    let app = app.path();
    let path = |name: &str| app.join(name).display().to_string();
    let target = "aarch64-apple-darwin";
    // Such a compiler or wrapper compiles nothing. Such a flag would end the app at a panic and
    // lose the short paths.
    let settings = format!(
        "[build]
rustc = \"false\"
rustc-wrapper = \"false\"
rustc-workspace-wrapper = \"false\"
[target.{target}]
rustflags = [\"-Cpanic=abort\"]
[env]
{CHILD} = \" from a file\"
"
    );
    fs::create_dir(app.join(".cargo")).unwrap();
    fs::write(app.join(".cargo/config.toml"), settings).unwrap();
    let manifest = package("first") + "[dependencies]\nlabels = '1'\n";
    let lock = format!(
        "version = 4\n{}dependencies = [\"labels\"]\n{}source = \"registry+https://github.com/rust-lang/crates.io-index\"\n",
        locked("first"), locked("labels")
    );
    write(
        app,
        &[
            ("modules/first/rust/Cargo.toml", &manifest),
            ("modules/first/rust/Cargo.lock", &lock),
        ],
    );
    let mut header = String::new();
    let mut args = vec!["clang".to_owned(), "-O1".into(), "-lc++".into()];
    for (name, module) in [("first", "LocalFirst"), ("second", "LocalSecond")] {
        let mut source = if name == "first" {
            streaming_provider()
        } else {
            PROVIDER.to_owned()
        }
        .replace("NAME", name);
        if name == "first" {
            source = source.replace(
                "assert_ne!",
                "labels::check(&args.label);\n        assert_ne!",
            );
        }
        let library = library_with_streams(app, name, &source, name == "first");
        let (archive, libraries) = library.archive(module, app, target, "13.0").unwrap();
        let object = app.join(name).with_extension("o");
        isolate(&archive, target, "13.0", module, &object, name == "first").unwrap();
        // The app's own Rust core brings a third standard library.
        let core = ["-u", UNWINDER, "-exported_symbol", UNWINDER];
        world::prelink(&archive, target, Some("13.0"), &core, &app.join("core.o")).unwrap();
        let exports = crate::run(
            "xcrun",
            &strings(&["nm", "-gUj", &path(&format!("{name}.o"))]),
        );
        let mut expected = ["call", "cancel", "close", "open"]
            .map(|call| format!("_exact_module_{module}_{call}"))
            .to_vec();
        if name == "first" {
            expected.extend(
                ["start", "next", "stop", "free"].map(|n| format!("_exact_module_{module}_{n}")),
            );
        }
        expected.push(UNWINDER.into());
        expected.sort();
        assert_eq!(exports.unwrap().lines().collect::<Vec<_>>(), expected);
        header.push_str(&library.header(module));
        args.push(object.display().to_string());
        args.extend(libraries.split_whitespace().map(str::to_owned));
    }
    for (name, source) in [
        ("calls.h", header.as_str()),
        ("host.c", HOST),
        (
            "cpp.cc",
            "#include <stdexcept>
struct Count { int *n; ~Count() { *n += 1; } };
extern \"C\" int cpp(void) {
  int n = 4;
  try { Count count{&n}; throw std::runtime_error(\"\"); } catch (const std::exception &) {}
  return n;
}",
        ),
        (
            "objc.m",
            "#import <Foundation/Foundation.h>
int objc(void) {
  @try { [NSException raise:@\"a\" format:@\"b\"]; } @catch (NSException *error) { return 6; }
  return 0;
}",
        ),
    ] {
        fs::write(app.join(name), source).unwrap();
        if !name.ends_with(".h") {
            args.push(path(name));
        }
    }
    args.push(path("core.o"));
    args.extend(strings(&["-framework", "Foundation", "-o", &path("host")]));
    crate::run("xcrun", &args).unwrap();
    assert_eq!(
        crate::run(&path("host"), &[]).unwrap().trim_end(),
        r#"0 "first: a from a file"
0 9
0 10
0 10
1 invalid number in the result
1 provider retired
0 "second: b from a file"
1 provider panicked
0 {"best":null,"rows":[{"id":"a","note":null},{"id":"b","note":"new"}],"title":"c"}
0 {"pixels":"/wEA","strips":[{"mask":null,"rows":["","/wE="]},{"mask":"","rows":[]}]}
0 {"pixels":"","strips":[{"mask":null,"rows":["",""]},{"mask":"","rows":[]}]}
1 invalid module field
1 provider panicked
5 6"#
    );
    // An app is stripped too, which removes the names of the linked files.
    crate::run("xcrun", &strings(&["strip", &path("host")])).unwrap();
    let host = fs::read(app.join("host")).unwrap();
    let contains = |text: &str| host.windows(text.len()).any(|w| w == text.as_bytes());
    assert!(contains("modules/first/rust/lib.rs"));
    assert!(contains("modules/second/rust/lib.rs"));
    assert!(contains("cargo/registry/src/cache/labels/src/lib.rs"));
    assert!(!contains(&std::env::var("CARGO_HOME").unwrap()));
    assert!(!contains(&app.file_name().unwrap().to_string_lossy()));
    assert!(!contains(&std::env::var("HOME").unwrap()));
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "hourly: builds the same module for the simulator and device"]
fn a_rust_provider_keeps_native_libraries_per_target() {
    let app = tempfile::tempdir().unwrap();
    let code = r#"
#[cfg(target_env = "sim")]
#[link(name = "CoreText", kind = "framework")]
unsafe extern "C" {}
#[link(name = "anguage-mode")]
unsafe extern "C" {}
"#;
    let provider = library(app.path(), "notes", &(PROVIDER.to_owned() + code));
    let out = tempfile::tempdir().unwrap();
    let sdk_name = "iphonesimulator";
    let sdk = crate::run("xcrun", &strings(&["--sdk", sdk_name, "--show-sdk-path"])).unwrap();
    let ctx = Build {
        out: out.path(),
        cache: out.path(),
        resources: out.path(),
        sdk: sdk.trim(),
        sdk_name,
        triple: "arm64-apple-ios17.0-simulator",
        has_exact_modules: false,
    };
    let build = |ctx: &Build| provider.build("LocalNotes", ctx).unwrap().link;
    let first = build(&ctx);
    let device = build(&Build {
        sdk_name: "iphoneos",
        triple: "arm64-apple-ios17.0",
        ..ctx
    });
    let warm = build(&ctx);
    assert!(first.iter().any(|x| x == "CoreText"));
    assert!(!device.iter().any(|x| x == "CoreText"));
    assert_eq!(first, warm);
    // The joined library name also spells a Swift driver option.
    fs::write(ctx.out.join("libanguage-mode.a"), b"!<arch>\n").unwrap();
    let mut cmd = strings(&[
        "--sdk",
        sdk_name,
        "swiftc",
        "-target",
        ctx.triple,
        "-sdk",
        ctx.sdk,
        "-L",
        ctx.out.to_str().unwrap(),
        "-emit-library",
        "-o",
        ctx.out.join("Probe.dylib").to_str().unwrap(),
    ]);
    cmd.extend(warm);
    crate::run_swift(&cmd, ctx.out).unwrap();
}

#[cfg(target_os = "macos")]
const SWIFT_HOST: &str = r##"
import Foundation
import ExactModules
import ExactAppModules

extension ExactSDKHost: ModuleServiceLifetime {}

@MainActor final class Calls {
  var begun = 0
}

@main @MainActor struct Host {
  static func main() async throws {
    alarm(60)
    let calls = Calls()
    let owner = NSObject()
    var host = AppModuleHost.owned(by: owner)
    @MainActor func invoke(_ id: UInt64, _ method: String, _ args: [String: String],
      _ publish: @MainActor (Data) -> Bool = { _ in true }) async throws -> Data {
      calls.begun += 1
      let context = CallContext(sessionId: 1, generation: 1, owner: 1, requestId: id,
        origin: .app, userActivation: false, foreground: true)
      let input = try JSONEncoder().encode(args)
      return try await invokeAppModule(host, "local/module-class." + method, context, input, publish)
    }
    @MainActor func call(_ id: UInt64, _ label: String) async throws -> String {
      let result = try await invoke(id, "read", ["label": label])
      return try JSONDecoder().decode(String.self, from: result)
    }

    let page = try await invoke(1, "page", ["title": "news"])
    precondition(String(decoding: page, as: UTF8.self) ==
      #"{"best":null,"rows":[{"id":"a","note":null},{"id":"b","note":"new"}],"title":"news"}"#)
    struct Strip: Decodable { let rows: [Data]; let mask: Data? }
    struct Photo: Decodable { let pixels: Data; let strips: [Strip] }
    let all = Data(0...255)
    let reversed = try JSONDecoder().decode(
      Photo.self, from: await invoke(1, "reverse", ["photo": all.base64EncodedString()]))
    precondition(reversed.pixels == Data(all.reversed()) && reversed.strips.count == 2)
    precondition(reversed.strips[0].rows == [Data(), Data([255, 254])])
    precondition(reversed.strips[0].mask == nil && reversed.strips[1].mask == Data())
    let folder = try await call(2, "folder")
    #if os(macOS)
      let place = "org.example.meter/modules/module-class"
    #else
      let place = "modules/module-class"
    #endif
    let expected = URL.applicationSupportDirectory.appending(path: place)
    precondition(folder == expected.path(percentEncoded: false))
    // The first of these calls keeps the worker, so the others wait.
    try await withThrowingTaskGroup(of: Void.self) { group in
      for ticket: UInt64 in 3...102 {
        group.addTask {
          do {
            _ = try await call(ticket, "wait")
            fatalError("wait returned")
          } catch ModuleCallError.declaredRefusal(let reason) {
            precondition(Task.isCancelled && ["stopped", "provider retired"].contains(reason))
          }
        }
      }
      while calls.begun < 102 { await Task.yield() }
      group.cancelAll()
      try await group.waitForAll()
    }
    let answer = try await call(103, "next")
    precondition(answer == "NAME: next")
    var values = [String]()
    let last = try await invoke(110, "samples", ["mode": "burst"]) {
      values.append(String(decoding: $0, as: UTF8.self))
      return true
    }
    precondition(values == (1...10).map(String.init) && last == Data("10".utf8))
    // Suppress frames and timers until the final flush. A direct publisher
    // would skip the scheduling request even if Rust coalesced the whole burst.
    let scheduled = AsyncStream<Void>.makeStream()
    host.forEachModule { $0.context.isLive = { scheduled.continuation.yield(()); return false } }
    var published = [Data]()
    let newest = try await invoke(111, "newest", [:]) {
      published.append($0)
      return true
    }
    host.forEachModule { $0.context.isLive = nil }
    scheduled.continuation.finish()
    var requests = scheduled.stream.makeAsyncIterator()
    let requested = await requests.next() != nil
    precondition(requested && published == [last] && newest == last)
    published.removeAll()
    let recent = try await invoke(112, "recent", [:]) {
      published.append($0)
      return true
    }
    precondition(published.suffix(2) == [Data("9".utf8), last] && recent == last)
    let final = try await invoke(113, "samples", ["mode": "panic"])
    precondition(final == Data("7".utf8))
    // Cancellation can reach the worker after the next stream opens.
    for (id, mode, error) in [(114, "empty", "empty stream"), (115, "fail", "offline")] {
      do {
        _ = try await invoke(UInt64(id), "samples", ["mode": mode])
        fatalError("missing stream refusal")
      } catch ModuleCallError.declaredRefusal(let reason) { precondition(reason == error) }
    }
    for (id, label, reason) in [(104, "panic", "provider panicked"), (105, "later", "provider retired")] {
      do {
        _ = try await call(UInt64(id), label)
        fatalError("missing refusal")
      } catch ModuleCallError.declaredRefusal(let message) {
        precondition(message == reason)
      }
    }
    weak var instance: ExactModule?
    host.forEachModule { instance = $0 }
    precondition(instance != nil)
    AppModuleHost.detach(from: owner)
    precondition(instance == nil)
    host = AppModuleHost.owned(by: owner)
    var stalled = [(URL, Task<Data, Error>)]()
    for id: UInt64 in 120...121 {
      let path = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
      var received = false
      let subscription = Task {
        try await invoke(id, "samples", ["mode": path.path]) { _ in
          received = true
          return true
        }
      }
      while !received { await Task.yield() }
      let reply = try await call(122, "open")
      precondition(reply == "NAME: open")
      if id == 120 { subscription.cancel() }
      else { AppModuleHost.detach(from: owner) }
      stalled.append((path, subscription))
    }
    // Only this task can release either hook.
    for (path, _) in stalled {
      while !FileManager.default.fileExists(atPath: path.appendingPathExtension("waiting").path) {
        try await Task.sleep(for: .milliseconds(50))
      }
    }
    #if os(macOS)
      let start = ContinuousClock.now
      finishMacStreams()
      let elapsed = start.duration(to: .now)
      precondition(elapsed >= .milliseconds(950) && elapsed < .milliseconds(1900), "Quit took \(elapsed)")
    #endif
    for (path, subscription) in stalled {
      try FileManager.default.removeItem(at: path.appendingPathExtension("waiting"))
      while !FileManager.default.fileExists(atPath: path.path) {
        try await Task.sleep(for: .milliseconds(50))
      }
      try FileManager.default.removeItem(at: path)
      _ = await subscription.result
    }
    #if os(macOS)
      host = AppModuleHost.owned(by: owner)
      let path = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
      defer { try? FileManager.default.removeItem(at: path) }
      var ready = false
      let live = Task {
        try await invoke(123, "live", ["path": path.path]) { _ in
          ready = true
          return true
        }
      }
      while !ready { await Task.yield() }
      AppModuleHost.detach(from: owner)
      finishMacStreams()
      let saved = try? String(contentsOf: path, encoding: .utf8)
      precondition(saved == "closed", "Quit returned before the Rust stream finished closing")
      _ = await live.result
    #endif
    print("retired")
  }
}
"##;

#[cfg(target_os = "macos")]
#[test]
#[ignore = "hourly: links and runs the installed Swift registration on an iOS simulator"]
fn a_rust_provider_answers_through_the_installed_registration() {
    let app = tempfile::tempdir().unwrap();
    let probe = swift_host(app.path(), Target::Ios);
    let sim = crate::simulator::Simulator::named_for_automation("rust-modules").unwrap();
    let result = sim.run_probe(&probe).unwrap();
    assert!(
        result.status.success() && result.stdout.trim_ascii() == b"retired",
        "{result:?}"
    );
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "hourly: links and runs a module's Swift on the Mac"]
fn a_rust_provider_answers_on_a_mac() {
    let app = tempfile::tempdir().unwrap();
    let probe = swift_host(app.path(), Target::Macos);
    let result = crate::run(probe.to_str().unwrap(), &[]);
    assert_eq!(result.unwrap().trim_end(), "retired");
}

/// A program without windows that calls the module of `app` through its generated Swift.
#[cfg(target_os = "macos")]
fn swift_host(app: &Path, host: Target) -> PathBuf {
    library_with_streams(app, "module-class", &streaming_provider(), true);
    let entry = app.join("app.contract");
    fs::write(
        &entry,
        r#"use read from "local/module-class"
component App:
  mutation answer as shape string
  action start:
    send answer = read(label="a")
  view:
    button "Read" press=start
"#,
    )
    .unwrap();
    build_probe(app, host, SWIFT_HOST)
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "links and runs the installed process module through Swift"]
fn mac_process_checks_the_program_before_calls_and_streams() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path();
    for (name, text) in local::install::files("process").unwrap() {
        let path = app.join("modules/process").join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }
    write(
        app,
        &[
            (
                "app.json",
                r#"{"app":{"id":"org.example.site","name":"Site"},"packages":["local/process"],"grants":["process.run git node echo sh"]}"#,
            ),
            (
                "app.contract",
                include_str!(
                    "../../../../../modules/schema/src/local/install/process/build.contract"
                ),
            ),
        ],
    );
    let source = r##"
import Foundation
import ExactModules
import ExactAppModules

extension ExactSDKHost: ModuleServiceLifetime {}

@main @MainActor struct Host {
  static func main() async throws {
    alarm(30)
    let owner = NSObject()
    let host = AppModuleHost.owned(by: owner)
    let (events, output) = AsyncStream<String>.makeStream()
    var lines = events.makeAsyncIterator()
    @MainActor func expect(_ text: String) async {
      FileHandle.standardError.write(Data("Waiting for \(text)\n".utf8))
      let got = await lines.next()
      precondition(got == text, "expected \(text), got \(String(describing: got))")
    }
    @MainActor func invoke(_ id: UInt64, _ method: String, _ command: String,
                           _ fields: [String: Any]) async throws -> Data {
      let context = CallContext(sessionId: 1, generation: 1, owner: 1, requestId: id,
        origin: .app, userActivation: false, foreground: true)
      var args = fields
      args["command"] = command
      if method == "start" || method == "run" {
        args["cwd"] = NSNull()
        args["env"] = NSNull()
        if method == "start" && args["input"] == nil { args["input"] = NSNull() }
      }
      let input = try JSONSerialization.data(withJSONObject: args)
      return try await invokeAppModule(host, "local/process." + method, context, input) { data in
        let line = try! JSONSerialization.jsonObject(with: data) as! [String: Any]
        output.yield("\(id) \(line["stream"] as! String) \(line["text"] as! String)")
        return true
      }
    }
    let echo = ["args": ["one", "two"]]
    let result = try await invoke(1, "run", "echo", echo)
    let value = try JSONSerialization.jsonObject(with: result) as! [String: Any]
    precondition(value["stdout"] as? String == "one two\n")

    // The first line proves that the writer has reached the pipe. Leave the rest unread.
    let slow = Task {
      try await invoke(2, "start", "sh",
        ["args": ["-c", "echo ready; read first; echo $first; exec sleep 60"], "input": "slow"])
    }
    await expect("2 stdout ready")
    let writer = Task {
      try await invoke(3, "writeInput", "sh",
        ["input": "slow", "text": "writing\n" + String(repeating: "x", count: 1 << 20)])
    }
    await expect("2 stdout writing")
    let fast = Task {
      try await invoke(4, "start", "sh", ["args": ["-c", "echo ready; exec cat"], "input": "fast"])
    }
    await expect("4 stdout ready")
    let write = ["input": "fast", "text": "hello\n"]
    let close = ["input": "fast"]
    let denied: [(String, [String: Any])] = [
      ("run", echo), ("start", echo), ("writeInput", write), ("closeInput", close)
    ]
    for (index, call) in denied.enumerated() {
      do {
        _ = try await invoke(UInt64(index + 5), call.0, "/bin/echo", call.1)
        fatalError("ungranted path accepted for \(call.0)")
      } catch ModuleCallError.declaredRefusal(let reason) {
        precondition(reason.contains("process.run"), reason)
      }
    }
    let written = try await invoke(9, "writeInput", "sh", write)
    precondition(written == Data("true".utf8))
    _ = try await invoke(10, "closeInput", "sh", close)
    await expect("4 stdout hello")
    await expect("4 exit 0")
    _ = try await fast.value
    writer.cancel()
    do {
      _ = try await writer.value
      fatalError("the full pipe accepted the write")
    } catch ModuleCallError.declaredRefusal(let reason) {
      precondition(reason.contains("cancelled"), reason)
    }
    slow.cancel()
    _ = await slow.result
    print("passed")
  }
}
"##;
    let probe = build_probe(app, Target::Macos, source);
    assert_eq!(
        crate::run(probe.to_str().unwrap(), &[]).unwrap().trim(),
        "passed"
    );
}

#[cfg(target_os = "macos")]
fn build_probe(app: &Path, host: Target, source: &str) -> PathBuf {
    let entry = app.join("app.contract");
    let plan = contract::compile_path(&entry).unwrap();
    let mac = host == Target::Macos;
    let packages = super::super::local::check(&plan, app, host).ok().unwrap();
    let (sdk_name, triple) = if mac {
        ("macosx", "arm64-apple-macos14.0")
    } else {
        ("iphonesimulator", "arm64-apple-ios17.0-simulator")
    };
    let sdk = crate::run("xcrun", &strings(&["--sdk", sdk_name, "--show-sdk-path"])).unwrap();
    let public = &app.join("out");
    fs::create_dir(public).unwrap();
    let ctx = Build {
        out: public,
        cache: public,
        resources: public,
        sdk: sdk.trim(),
        sdk_name,
        triple,
        has_exact_modules: false,
    };
    let mut sources = Vec::new();
    let mut args = packages.attach_development(&ctx, &mut sources).unwrap();
    if mac {
        // A bundle has this file beside its program.
        let info = public.join("Info.plist");
        let id = "<key>CFBundleIdentifier</key><string>org.example.meter</string>";
        fs::write(&info, format!("<plist><dict>{id}</dict></plist>")).unwrap();
        let section = [
            "-sectcreate",
            "__TEXT",
            "__info_plist",
            info.to_str().unwrap(),
        ];
        args.extend(swift_args("-Xlinker", section));
    } else {
        let out = &public.join("installed");
        args = packages
            .attach_installed(&Build { out, ..ctx }, public)
            .unwrap();
    }
    let probe = public.join("Probe");
    let main = public.join("Host.swift");
    let mut source = source.to_owned();
    if mac && packages.rust_streams() {
        source.push_str(super::super::calls::FINISH_MAC_STREAMS);
    }
    fs::write(&main, source).unwrap();
    let mut cmd = strings(&[
        "--sdk",
        sdk_name,
        "swiftc",
        "-sdk",
        ctx.sdk,
        "-target",
        ctx.triple,
        "-I",
        public.to_str().unwrap(),
        "-L",
        public.to_str().unwrap(),
        "-parse-as-library",
        main.to_str().unwrap(),
        "-o",
        probe.to_str().unwrap(),
    ]);
    for source in sources {
        if source.ends_with("AppModules.swift") || source.ends_with("NativeProviders.swift") {
            cmd.push(source.display().to_string());
        }
    }
    cmd.extend(args);
    cmd.extend(strings(&["-lExactModules", "-lExactAppModules"]));
    crate::run_swift(&cmd, public).unwrap();
    probe
}

#[cfg(target_os = "macos")]
#[test]
fn a_provider_reads_only_files_that_the_release_covers() {
    let app = tempfile::tempdir().unwrap();
    let app = app.path();
    fs::write(app.join("notes.txt"), "outside").unwrap();
    let reads = |path: &str| {
        let text = format!("&(args.label + include_str!({path:?}))");
        let library = library(
            app,
            "notes",
            &PROVIDER.replace("args.label)", &format!("{text})")),
        );
        library.archive("LocalNotes", app, "aarch64-apple-darwin", "13.0")
    };
    let error = reads("../../../notes.txt").unwrap_err();
    assert!(
        error.contains("notes.txt, which the release does not cover"),
        "{error}"
    );
    fs::write(app.join("modules/notes/rust/notes.txt"), "inside").unwrap();
    reads("notes.txt").unwrap();
}

#[cfg(target_os = "macos")]
fn package(name: &str) -> String {
    format!("[package]\nname = {name:?}\nversion = \"1.0.0\"\nedition = \"2021\"\n")
}

#[cfg(target_os = "macos")]
fn locked(name: &str) -> String {
    format!("[[package]]\nname = {name:?}\nversion = \"1.0.0\"\n")
}

#[cfg(unix)]
fn write(app: &Path, files: &[(&str, &str)]) {
    for (path, text) in files {
        let path = app.join(path);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }
}

#[cfg(target_os = "macos")]
#[test]
fn the_build_refuses_a_crate_that_the_release_does_not_cover() {
    let app = tempfile::tempdir().unwrap();
    let app = app.path();
    let uses = |names: &[&str]| {
        let rows = names.iter().map(|name| format!("{name} = \"1\"\n"));
        format!("[dependencies]\n{}", rows.collect::<String>())
    };
    write(
        app,
        &[
            ("inner/Cargo.toml", &package("inner")),
            ("inner/src/lib.rs", "pub const WORD: &str = \"a\";"),
            ("modules/notes/rust/inner/Cargo.toml", &package("inner")),
            (
                "modules/notes/rust/inner/src/lib.rs",
                "pub const WORD: &str = \"a\";",
            ),
            (
                "words/Cargo.toml",
                &(package("words") + &uses(&["inner"]) + "[lib]\nproc-macro = true\n"),
            ),
            (
                "words/src/lib.rs",
                "use proc_macro::TokenStream;\n#[proc_macro]\n\
                 pub fn word(_: TokenStream) -> TokenStream { inner::WORD.parse().unwrap() }",
            ),
            // Cargo treats a crate in a folder that replaces the registry as a download.
            (
                "modules/notes/rust/crates/outer/Cargo.toml",
                &(package("outer") + &uses(&["inner"])),
            ),
            (
                "modules/notes/rust/crates/outer/.cargo-checksum.json",
                "{\"files\":{}}",
            ),
            (
                "modules/notes/rust/crates/outer/src/lib.rs",
                "pub use inner::WORD;",
            ),
        ],
    );
    let patch = |path: &str| format!("[patch.crates-io]\ninner = {{ path = {path:?} }}\n");
    let build = |names: &[&str], config: &str, manifest: &str| {
        let manifest = package("notes") + manifest;
        let mut lock = format!(
            "version = 4\n{}{}dependencies = {names:?}\n",
            locked("inner"),
            locked("notes")
        );
        let outer = locked("outer")
            + "source = \"registry+https://github.com/rust-lang/crates.io-index\"\n\
               dependencies = [\"inner\"]\n";
        let words = locked("words") + "dependencies = [\"inner\"]\n";
        for (name, package) in [("outer", outer), ("words", words)] {
            if names.contains(&name) {
                lock += &package;
            }
        }
        let config = "[source.crates-io]\nreplace-with = \"folder\"\n\
                      [source.folder]\ndirectory = \"modules/notes/rust/crates\"\n"
            .to_owned()
            + config;
        write(
            app,
            &[
                (".cargo/config.toml", &config),
                ("modules/notes/rust/Cargo.lock", &lock),
                ("modules/notes/rust/Cargo.toml", &manifest),
            ],
        );
        let word = format!("args.label + {}::WORD)", names[0]);
        let library = library(app, "notes", &PROVIDER.replace("args.label)", &word));
        library.archive("LocalNotes", app, "aarch64-apple-darwin", "13.0")
    };
    let local = patch("../../../inner");
    let path = |name: &str| format!("{name} = {{ path = \"../../../{name}\" }}\n");
    for (names, config, manifest, expected) in [
        (
            &["inner"][..],
            patch("inner"),
            uses(&["inner"]),
            "inner/src/lib.rs, which the release does not cover",
        ),
        (
            &["inner"],
            patch("modules/notes/rust/inner"),
            uses(&["inner"]),
            "rust/inner/src/lib.rs, which the release does not cover",
        ),
        // The provider names this crate by path, but a configuration makes a macro use it.
        (
            &["inner", "words"],
            patch("inner"),
            uses(&[]) + &path("inner") + &path("words"),
            "inner/src/lib.rs, because Cargo does not report",
        ),
        (
            &["outer"],
            String::new(),
            uses(&["outer"]) + &local,
            "inner/src/lib.rs, because Cargo does not report",
        ),
        (
            &["inner", "outer"],
            String::new(),
            uses(&["inner", "outer"]) + &local,
            "outer/src/lib.rs, because Cargo does not report",
        ),
    ] {
        let error = build(names, &config, &manifest).unwrap_err();
        assert!(error.contains(expected), "{error}");
    }
    build(&["inner"], "", &(uses(&["inner"]) + &local)).unwrap();
}

#[cfg(target_os = "macos")]
#[test]
fn a_dependency_generates_code_from_its_own_files() {
    let dir = tempfile::tempdir_in(".").unwrap();
    let app = Path::new(dir.path().file_name().unwrap());
    // Neither setting may hide a file that the build reads.
    let root = app.canonicalize().unwrap();
    let config = format!(
        "[build]\nbuild-dir = {:?}\ndep-info-basedir = {root:?}\n",
        root.join("elsewhere")
    );
    let package = |name: &str| format!("[package]\nname = {name:?}\nversion = \"1.0.0\"\n");
    // A manifest without an edition uses Rust 2015, including for the generated API.
    let provider = package("notes") + "[dependencies]\nwords = { path = \"../../../words\" }\n";
    let lock = format!(
        "version = 4\n{}dependencies = [\"words\"]\n{}",
        locked("notes"),
        locked("words")
    );
    write(
        app,
        &[
            (".cargo/config.toml", &config),
            ("modules/notes/rust/Cargo.toml", &provider),
            ("modules/notes/rust/Cargo.lock", &lock),
            ("words/Cargo.toml", &package("words")),
            (
                "words/src/lib.rs",
                "include!(concat!(env!(\"OUT_DIR\"), \"/words.rs\"));",
            ),
            ("words/list/a.txt", "a"),
            ("words/tests/a.txt", "a"),
            ("shared/b.txt", "b"),
        ],
    );
    let build = |folder: &str| {
        let script = r#"fn main() {
    println!("cargo::rerun-if-changed=FOLDER");
    println!("cargo::rerun-if-changed=absent.txt");
    let words = std::env::var("OUT_DIR").unwrap() + "/words.rs";
    std::fs::write(words, "pub const WORD: &str = \"a\";").unwrap();
}"#;
        fs::write(app.join("words/build.rs"), script.replace("FOLDER", folder)).unwrap();
        let provider = String::from("extern crate words;\n")
            + &PROVIDER.replace("args.label)", "args.label + words::WORD)");
        let library = library(app, "notes", &provider);
        library.archive("LocalNotes", app, "aarch64-apple-darwin", "13.0")
    };
    for folder in ["list", ".", "src/../list"] {
        build(folder).unwrap();
    }
    let target = app.canonicalize().unwrap().join("target");
    let elsewhere = tempfile::tempdir().unwrap();
    let alias = elsewhere.path().join("app");
    std::os::unix::fs::symlink(app, &alias).unwrap();
    std::os::unix::fs::symlink("list/a.txt", app.join("words/link")).unwrap();
    for outside in [
        "../shared",
        "../absent.txt",
        ".exact/absent.txt",
        "link",
        &format!("{}/words/list", alias.display()),
        "../shared/../words/list",
        &format!("../../{}/words/list", app.file_name().unwrap().display()),
        &format!("{}/../words/list", target.display()),
        &format!("{}/../shared/../target/absent.txt", target.display()),
    ] {
        let error = build(outside).unwrap_err();
        let expected = format!("{outside}, which the release does not cover");
        assert!(error.contains(&expected), "{error}");
    }
}

#[cfg(target_os = "macos")]
#[test]
fn an_app_keeps_what_rust_runs_as_it_opens() {
    let app = tempfile::tempdir().unwrap();
    let app = app.path();
    // No code names the function of the crate, nor the one of the provider's own module.
    let opens = "extern \"C\" fn open() { println!(\"opened\"); }
#[used]
#[unsafe(link_section = \"__DATA,__mod_init_func\")]
static OPEN: extern \"C\" fn() = open;
";
    // With this many units the compiler puts each module in its own member of the library.
    let manifest = package("notes")
        + "[dependencies]\nwords = { path = \"../../../words\" }\n\
           [profile.release]\ncodegen-units = 256\n";
    let lock = format!(
        "version = 4\n{}dependencies = [\"words\"]\n{}",
        locked("notes"),
        locked("words")
    );
    write(
        app,
        &[
            ("modules/notes/rust/Cargo.toml", &manifest),
            ("modules/notes/rust/Cargo.lock", &lock),
            ("modules/notes/rust/opens.rs", opens),
            ("words/Cargo.toml", &package("words")),
            ("words/src/lib.rs", opens),
            ("host.c", "int main(void) { return 0; }"),
        ],
    );
    let provider = format!("mod opens;\nuse words as _;\n{PROVIDER}");
    let library = library(app, "notes", &provider);
    let target = "aarch64-apple-darwin";
    let (archive, libraries) = library.archive("LocalNotes", app, target, "13.0").unwrap();
    let path = |name: &str| app.join(name).display().to_string();
    isolate(
        &archive,
        target,
        "13.0",
        "LocalNotes",
        &app.join("notes.o"),
        false,
    )
    .unwrap();
    let mut args = strings(&["clang", "-Wl,-dead_strip", "-o", &path("host")]);
    args.extend([path("host.c"), path("notes.o")]);
    args.extend(libraries.split_whitespace().map(str::to_owned));
    crate::run("xcrun", &args).unwrap();
    assert_eq!(crate::run(&path("host"), &[]).unwrap(), "opened\nopened");
}

#[test]
fn a_rust_provider_cannot_handle_launch_or_spotlight() {
    let app = tempfile::tempdir().unwrap();
    let manifest = r#"{"app":{"name":"Notes","id":"org.example.notes"},"packages":["local/notes"],"grants":["GRANT"]}"#;
    let source = "use read from \"local/notes\"\n\ncomponent App:\n  resource word = read(label=\"tea\") as shape string\n  view:\n    text word\n";
    let module = "module:\n  requires GRANT\n  read read(label: string) -> string\n";
    for (grant, expected) in [
        (
            "app.launch",
            "local/notes requires app.launch, which needs a provider written in Swift",
        ),
        (
            "app.spotlight",
            "local/notes requires app.spotlight. Supply spotlightRoute(for:) in a Swift provider.",
        ),
    ] {
        write(
            app.path(),
            &[
                ("app.json", &manifest.replace("GRANT", grant)),
                ("app.contract", source),
                (
                    "modules/notes/module.contract",
                    &module.replace("GRANT", grant),
                ),
                ("modules/notes/rust/lib.rs", PROVIDER),
            ],
        );
        let plan = contract::compile_path(&app.path().join("app.contract")).unwrap();
        let error = super::super::local::ios(&plan, app.path()).err().unwrap();
        assert_eq!(error, expected);
    }
}

#[test]
fn a_reader_takes_pictures_from_a_swift_provider_on_the_mac() {
    let app = tempfile::tempdir().unwrap();
    write(
        app.path(),
        &[
            (
                "app.json",
                r#"{"app":{"name":"Book","id":"org.example.book"},"packages":["local/notes"]}"#,
            ),
            (
                "app.contract",
                "use picture from \"local/notes\"\n\ncomponent App:\n  view:\n    iframe \"data:text/html,Book\" sandbox=\"\" fetch=picture()\n",
            ),
            (
                "modules/notes/module.contract",
                "type Picture = { type: string, body: bytes }\nmodule:\n  async picture(entry: string) -> Picture\n",
            ),
            ("modules/notes/rust/lib.rs", PROVIDER),
        ],
    );
    let plan = contract::compile_path(&app.path().join("app.contract")).unwrap();
    let error = super::super::local::macos(&plan, app.path()).err().unwrap();
    assert_eq!(error, "Use a Swift provider for `fetch=` in local/notes.");
    let refusals = crate::admit_ios_plan(&plan, app.path(), false).unwrap_err();
    let remedy = "Put the pictures into the page as data: addresses on this host";
    assert!(
        refusals.iter().any(|r| r.message.contains(remedy)),
        "{refusals:?}"
    );
}
