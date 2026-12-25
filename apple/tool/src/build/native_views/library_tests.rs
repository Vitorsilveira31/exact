use super::*;
#[cfg(target_os = "macos")]
use crate::strings;
use std::{
    ffi::c_void,
    sync::{
        mpsc::{channel, Receiver, Sender},
        Mutex,
    },
};
use worker::{Context, Fields, Json, Reply, Service, Worker};

#[allow(dead_code)]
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
                let fields = Json::Object(fields.clone());
                let mut record = Json::Object(Default::default());
                record["label"] = fields["label"].clone();
                record["folder"] = context.data_dir()?.display().to_string().into();
                Ok(record)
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
    let waiting: Vec<_> = (2..=31).map(|n| send(&worker, n, "count", "{}")).collect();
    let last = send(&worker, 32, "count", "{}");
    // This refusal comes before `call` returns.
    let refused = send(&worker, 33, "count", "{}").try_recv().unwrap();
    assert_eq!(refused.0, worker::BUSY);
    // Cancel the running call last, or the next one could start before its own cancel.
    (1..=31).rev().for_each(|ticket| worker.cancel(ticket));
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
fn a_panic_fails_its_call_and_every_later_one() {
    let worker = Worker::open::<Provider>(PathBuf::new());
    let panicked = send(&worker, 1, "panic", "{}").recv().unwrap();
    assert_eq!(panicked, (worker::REFUSED, "provider panicked".into()));
    let later = send(&worker, 2, "count", "{}").recv().unwrap();
    assert_eq!(later, (worker::REFUSED, "provider retired".into()));
}

/// An app with one Rust module, `local/<name>`, whose operations read a label and a page.
fn library(app: &Path, name: &str, provider: &str) -> Library {
    let dir = app.join("modules").join(name);
    // The generated code must not need the two names that these records take.
    let declaration = "type Default = { id: string, note: string? }
type From = { id: string }
type Page = { title: string, rows: Default[], best: From? }
module:
  async read(label: string) -> string
  read page(title: string) -> Page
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
    fs::write(dir.join("module.contract"), declaration).unwrap();
    fs::write(dir.join("rust/lib.rs"), provider).unwrap();
    let schema = local::interface(app, &format!("local/{name}")).unwrap();
    let inputs = local::rust::inputs(&dir).unwrap();
    Library::new(&schema, dir.join("rust"), inputs).unwrap()
}

const PROVIDER: &str = r#"
use super::api::{Context, Default, Operations, Page, PageArgs, ReadArgs};

#[derive(Default)]
pub struct Provider;

impl Operations for Provider {
    fn read(&mut self, _: &Context, args: ReadArgs) -> Result<String, String> {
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
}
"#;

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
  call(exact_module_LocalFirst_call, first, "read", "{\"label\":\"a\"}");
  call(exact_module_LocalSecond_call, second, "read", "{\"label\":\"b\"}");
  call(exact_module_LocalSecond_call, second, "read", "{\"label\":\"panic\"}");
  call(exact_module_LocalFirst_call, first, "page", "{\"title\":\"c\"}");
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
        // No variable of the developer may reach a provider.
        let output = std::process::Command::new(std::env::current_exe().unwrap())
            .arg("rust_providers_join_an_app_with_other_unwinders")
            .env(CHILD, " from the developer")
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
    let mut header = String::new();
    let mut args = vec!["clang".to_owned(), "-O1".into(), "-lc++".into()];
    for (name, module) in [("first", "LocalFirst"), ("second", "LocalSecond")] {
        let library = library(app, name, &PROVIDER.replace("NAME", name));
        let (archive, libraries) = library.archive(module, app, target, "13.0").unwrap();
        let object = app.join(name).with_extension("o");
        isolate(&archive, target, "13.0", module, &object).unwrap();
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
        expected.push(UNWINDER.into());
        expected.sort();
        assert_eq!(exports.unwrap().lines().collect::<Vec<_>>(), expected);
        header.push_str(&HEADER.replace("ModuleName", module));
        args.push(object.display().to_string());
        args.extend(libraries);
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
0 "second: b from a file"
1 provider panicked
0 {"best":null,"rows":[{"id":"a","note":null},{"id":"b","note":"new"}],"title":"c"}
1 provider panicked
5 6"#
    );
    // An app is stripped too, which removes the names of the linked files.
    crate::run("xcrun", &strings(&["strip", &path("host")])).unwrap();
    let host = fs::read(app.join("host")).unwrap();
    let contains = |text: &str| host.windows(text.len()).any(|w| w == text.as_bytes());
    assert!(contains("modules/first/rust/lib.rs"));
    assert!(contains("modules/second/rust/lib.rs"));
    assert!(!contains(&app.file_name().unwrap().to_string_lossy()));
    assert!(!contains(&std::env::var("HOME").unwrap()));
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "hourly: compiles a Rust provider and its Swift with Xcode"]
fn a_rust_provider_compiles_with_its_swift_for_the_simulator() {
    let app = tempfile::tempdir().unwrap();
    let app = app.path();
    library(app, "first", PROVIDER);
    let entry = app.join("app.contract");
    fs::write(
        &entry,
        r#"use read from "local/first"
component App:
  mutation answer as shape string
  action start:
    send answer = read(label="a")
  view:
    button "Read" press=start
"#,
    )
    .unwrap();
    let plan = contract::compile_path(&entry).unwrap();
    let packages = super::super::local::ios(&plan, app).unwrap();
    let sdk_name = "iphonesimulator";
    let sdk = crate::run("xcrun", &strings(&["--sdk", sdk_name, "--show-sdk-path"])).unwrap();
    let out = tempfile::tempdir().unwrap();
    let ctx = Build {
        out: out.path(),
        cache: out.path(),
        resources: out.path(),
        sdk: sdk.trim(),
        sdk_name,
        triple: "arm64-apple-ios17.0-simulator",
        has_exact_modules: false,
    };
    let link = packages.attach(&ctx, &mut Vec::new()).unwrap();
    assert!(link.iter().any(|arg| arg.ends_with("LocalFirstRust.o")));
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

#[cfg(target_os = "macos")]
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
    let app = tempfile::tempdir().unwrap();
    let app = app.path();
    // Neither setting may hide a file that the build reads.
    let config = format!(
        "[build]\nbuild-dir = {:?}\ndep-info-basedir = {app:?}\n",
        app.join("elsewhere")
    );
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
        let provider = PROVIDER.replace("args.label)", "args.label + words::WORD)");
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
    isolate(&archive, target, "13.0", "LocalNotes", &app.join("notes.o")).unwrap();
    let mut args = strings(&["clang", "-Wl,-dead_strip", "-o", &path("host")]);
    args.extend([path("host.c"), path("notes.o")]);
    args.extend(libraries);
    crate::run("xcrun", &args).unwrap();
    assert_eq!(crate::run(&path("host"), &[]).unwrap(), "opened\nopened");
}

#[test]
fn the_app_names_no_folder_of_the_developer() {
    let app = tempfile::tempdir().unwrap();
    let mut library = library(app.path(), "notes", PROVIDER);
    library.inputs.insert("/crates/words/Cargo.toml".into());
    let variables = [("HOME", "/developer"), ("CARGO_HOME", "/cache")];
    let flags = library.shorter_paths(
        "/developer/target".as_ref(),
        "/toolchains/stable",
        &variables
            .map(|(name, value)| (name.into(), value.into()))
            .into(),
    );
    let expected = [
        "/=",
        "/cache=cargo",
        "/developer=~",
        "/developer/target=target",
        "/toolchains/stable=rust",
    ]
    .map(|folder| format!("--remap-path-prefix={folder}"));
    assert_eq!(flags.unwrap(), expected.join("\u{1f}"));
}

#[test]
fn the_lock_covers_a_crate_that_cargo_downloads() {
    let app = tempfile::tempdir().unwrap();
    let library = library(app.path(), "notes", PROVIDER);
    let record = app.path().join("notes.d");
    fs::write(&record, "").unwrap();
    let variables = [("CARGO_HOME".into(), "/cache".into())].into();
    let check = |source: &str| {
        let row = serde_json::json!({
            "reason": "compiler-artifact",
            "target": { "src_path": source },
        });
        library.check_inputs(&record, &row.to_string(), "/stage".as_ref(), &variables)
    };
    check("/cache/registry/src/index/words/lib.rs").unwrap();
    check("/cache/git/checkouts/words/lib.rs").unwrap();
    assert!(check("/cache/words/lib.rs").is_err());
}

#[cfg(unix)]
#[test]
fn a_build_reads_nothing_else_through_its_own_folder() {
    let app = tempfile::tempdir().unwrap();
    let app = app.path().canonicalize().unwrap();
    let library = library(&app, "notes", PROVIDER);
    let out = app.join("target/out");
    fs::create_dir_all(out.join("links/.exact")).unwrap();
    write(&out, &[("words.rs", ""), ("folder/words.rs", "")]);
    for (link, to) in [
        ("target/out/notes", "../../modules/notes/rust"),
        ("target/out/later.rs", "../../absent.rs"),
        // The first of these leads out of the build's folder, and the other one back.
        ("target/out/links/.exact/choice.rs", "../../../../choice.rs"),
        ("choice.rs", "target/out/words.rs"),
    ] {
        std::os::unix::fs::symlink(to, app.join(link)).unwrap();
    }
    let check = |path: &Path| {
        let record = app.join("notes.d");
        fs::write(&record, format!("notes.a: {}\n", path.display())).unwrap();
        library.check_inputs(&record, "", &app.join("stage"), &BTreeMap::new())
    };
    for path in ["words.rs", "absent.rs", "folder", "../out/words.rs"] {
        check(&out.join(path)).unwrap();
    }
    let source = "modules/notes/rust/lib.rs";
    check(&app.join(source)).unwrap();
    let above = app.parent().unwrap();
    let back = above.join("..").join(above.file_name().unwrap());
    for path in [
        // Cargo leaves nothing of a path to its own base folder.
        PathBuf::new(),
        out.join("notes/lib.rs"),
        out.join("later.rs"),
        out.join("links/.exact/choice.rs"),
        out.join("links"),
        out.join("../..").join(source),
        out.join("absent/../../..").join(source),
        out.join("../../modules/../target/out/words.rs"),
        out.join("notes/../../../target/out/words.rs"),
        app.join("modules/../target/out/words.rs"),
        back.join(app.file_name().unwrap()).join(source),
    ] {
        assert!(check(&path).is_err(), "{}", path.display());
    }
}

#[test]
fn a_build_record_names_each_file_it_read() {
    let record = "/out/lib.a: /app/my\\ module/lib.rs /app/data.json\n\n/app/data.json:\n";
    let files: Vec<_> = recorded(record).collect();
    assert_eq!(
        files,
        ["/app/my module/lib.rs", "/app/data.json"].map(PathBuf::from)
    );
}
