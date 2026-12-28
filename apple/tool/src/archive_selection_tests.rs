/// Runs a Cargo build and returns the static archive Cargo reports for `package`'s library.
#[cfg(any(target_os = "linux", target_os = "macos"))]
fn built_archive(build: &mut std::process::Command, package: &str) -> std::path::PathBuf {
    let output = build
        .arg("--message-format=json-render-diagnostics")
        .output()
        .unwrap();
    assert!(
        output.status.success(),
        "{build:?}: {}",
        String::from_utf8_lossy(&output.stderr)
    );
    let library = package.replace('-', "_");
    String::from_utf8(output.stdout)
        .unwrap()
        .lines()
        .filter_map(|line| serde_json::from_str::<serde_json::Value>(line).ok())
        .filter(|message| {
            message["reason"] == "compiler-artifact"
                && message["target"]["name"]
                    .as_str()
                    .is_some_and(|name| name.replace('-', "_") == library)
        })
        .flat_map(|message| message["filenames"].as_array().cloned().unwrap_or_default())
        .filter_map(|file| file.as_str().map(std::path::PathBuf::from))
        .find(|file| file.extension().is_some_and(|extension| extension == "a"))
        .unwrap_or_else(|| panic!("Cargo reported no static archive for {package}"))
}

/// The package's release archive, built by the device recipe through its wrapper snapshot.
#[cfg(any(target_os = "linux", target_os = "macos"))]
fn device_archive(
    root: &std::path::Path,
    target: &std::path::Path,
    package: &str,
) -> std::path::PathBuf {
    let target_dir = target.to_str().unwrap();
    let mut args: Vec<String> = [
        "build",
        "--locked",
        "-p",
        package,
        "--lib",
        "--release",
        "--config",
        "toolchain/device/release.toml",
        "--target-dir",
        target_dir,
    ]
    .map(String::from)
    .into();
    let snapshots = target.join("device-link-inputs");
    let mut cargo = crate::build::device_cargo(root, &snapshots, &mut args).unwrap();
    cargo
        .current_dir(root)
        .env("CARGO_INCREMENTAL", "0")
        .args(args);
    built_archive(&mut cargo, package)
}

#[cfg(any(target_os = "linux", target_os = "macos"))]
fn link_probe_work_dir(target: &std::path::Path, name: &str) -> std::path::PathBuf {
    let stamp = std::time::SystemTime::UNIX_EPOCH
        .elapsed()
        .unwrap()
        .as_nanos();
    let work = target.join(format!("{name}-{}-{stamp}", std::process::id()));
    std::fs::create_dir_all(target).unwrap();
    std::fs::create_dir(&work).unwrap();
    work
}

#[cfg(target_os = "linux")]
#[test]
#[ignore = "builds and links the release session archive with the Linux linker"]
fn list_seek_registry_archive_keeps_seek_code_outside_the_window_row() {
    use std::{fs, process::Command};

    fn run(command: &mut Command) -> String {
        let output = command.output().unwrap();
        assert!(
            output.status.success(),
            "{command:?}: {}",
            String::from_utf8_lossy(&output.stderr)
        );
        String::from_utf8(output.stdout).unwrap()
    }

    let root = crate::root();
    let target = root.join("target");
    let archive = device_archive(&root, &target, "exact-apple-session");
    let work = link_probe_work_dir(&target, "apple-seek-rows");
    let source = work.join("rows.c");
    let binary = work.join("rows");
    let mut results = Vec::new();
    for (selected, rows) in [(false, &["lists"][..]), (true, &["lists", "list_seek"][..])] {
        let (header, _) = emit(rows, false).unwrap();
        let seek = if selected {
            "exact_links_list_seek(links);"
        } else {
            ""
        };
        fs::write(
            &source,
            format!("{header}\nint main(void) {{\n    void *links = exact_links_create();\n    exact_links_lists(links);\n    {seek}\n    return links == 0;\n}}\n"),
        )
        .unwrap();
        run(Command::new("cc")
            .arg(&source)
            .arg(&archive)
            .args(["-Wl,--gc-sections", "-ldl", "-lpthread", "-lm", "-o"])
            .arg(&binary));
        run(&mut Command::new(&binary));
        let symbols = run(Command::new("nm")
            .args(["--defined-only", "--demangle=rust"])
            .arg(&binary));
        assert!(symbols
            .lines()
            .any(|line| line.ends_with(" T exact_links_lists")));
        let seek_symbols: Vec<_> = symbols
            .lines()
            .filter(|line| {
                [
                    "::drive_seek",
                    "::apply_into_views",
                    "::continue_document_commit",
                    "IntoView>::queue_command",
                ]
                .iter()
                .any(|symbol| line.contains(symbol))
            })
            .map(str::to_owned)
            .collect();
        results.push(seek_symbols);
    }
    fs::remove_dir_all(&work).unwrap();
    assert!(
        results[0].is_empty(),
        "window row retained {:?}",
        results[0]
    );
    assert!(results[1]
        .iter()
        .any(|symbol| symbol.ends_with("IntoView>::queue_command")));
}
#[cfg(target_os = "macos")]
const DRIVER_SYMBOLS: [(&str, &str); 5] = [
    ("fulfill_reported", "16fulfill_reported"),
    ("drive_seek", "10drive_seek"),
    ("apply_into_views", "16apply_into_views"),
    ("LiveUndo::restore", "8LiveUndo7restore"),
    ("collection_feedback_turn", "24collection_feedback_turn"),
];

#[cfg(target_os = "macos")]
#[test]
#[ignore = "builds the Canvas input archive with its drawing configuration"]
fn canvas_input_archive_omits_the_captured_constructors() {
    use std::process::Command;

    let root = crate::root();
    let target = root.join("target");
    let archive = built_archive(
        Command::new("cargo")
            .current_dir(&root)
            .env("CARGO_INCREMENTAL", "0")
            .env(
                "RUSTFLAGS",
                "--cfg exact_native --cfg exact_canvas_draw --cfg exact_apple_canvas",
            )
            .args([
                "build",
                "--locked",
                "-p",
                "exact-apple-inputs",
                "--lib",
                "--features",
                "exact-apple-session/canvas-draw",
                "--target-dir",
            ])
            .arg(&target),
        "exact-apple-inputs",
    );
    let nm = Command::new("xcrun")
        .args(["nm", "--no-llvm-bc", "-gUj"])
        .arg(&archive)
        .output()
        .unwrap();
    assert!(
        nm.status.success(),
        "{}",
        String::from_utf8_lossy(&nm.stderr)
    );
    let symbols = String::from_utf8(nm.stdout).unwrap();
    assert!(symbols
        .lines()
        .any(|symbol| symbol == "_exact_links_create"));
    let constructors: Vec<_> = symbols
        .lines()
        .filter(|symbol| symbol.starts_with("_exact_clock_shown_create"))
        .collect();
    assert!(
        constructors.is_empty(),
        "drawing archive exports {constructors:?}"
    );
}

#[cfg(target_os = "macos")]
fn text_section(map: &str) -> (u64, u64) {
    map.lines()
        .find_map(|line| {
            let row = line.strip_suffix("\t__TEXT\t__text")?;
            let (address, size) = row.split_once('\t').expect("section address and size");
            Some((map_hex(address), map_hex(size)))
        })
        .expect("__TEXT,__text link-map section")
}

#[cfg(target_os = "macos")]
fn map_hex(value: &str) -> u64 {
    u64::from_str_radix(value.strip_prefix("0x").expect("link-map hex prefix"), 16)
        .expect("hexadecimal link-map field")
}

#[cfg(target_os = "macos")]
fn live_symbols(map: &str) -> impl Iterator<Item = (u64, &str, u64)> {
    let (_, symbols) = map
        .split_once("# Symbols:\n# Address\tSize    \tFile  Name\n")
        .expect("live link-map symbols");
    symbols
        .lines()
        .take_while(|line| *line != "# Dead Stripped Symbols:")
        .filter(|line| line.starts_with("0x"))
        .map(|line| {
            let (address, row) = line.split_once('\t').expect("symbol address");
            let (size, name) = row.split_once('\t').expect("symbol size");
            let (_, name) = name.split_once("] ").expect("symbol object");
            (map_hex(address), name, map_hex(size))
        })
}

#[cfg(target_os = "macos")]
fn keeper_bytes(map: &str, prefix: &str) -> u64 {
    let name = format!("_{prefix}_keep_turns");
    live_symbols(map)
        .filter(|(_, symbol, _)| *symbol == name)
        .map(|(_, _, size)| size)
        .sum()
}

#[cfg(target_os = "macos")]
#[derive(Clone, Copy, Default)]
struct DriverBytes {
    total: [u64; 5],
    view_retention: u64,
}

#[cfg(target_os = "macos")]
fn driver_symbol_bytes(map: &str) -> DriverBytes {
    let mut bytes = DriverBytes::default();
    let (start, size) = text_section(map);
    let text = start..start + size;
    for (address, name, size) in live_symbols(map) {
        if text.contains(&address) && name.contains("12exact_runner") {
            for (index, (_, encoded)) in DRIVER_SYMBOLS.iter().enumerate() {
                if name.contains(encoded) {
                    bytes.total[index] += size;
                    // Ordinary commits and seeks both retain live view IDs.
                    // LTO can name their shared retain functions after the seek closure.
                    if index == 2 && name.starts_with("__RINv") && name.contains("6retainNC") {
                        bytes.view_retention += size;
                    }
                }
            }
        }
    }
    bytes
}

#[cfg(target_os = "macos")]
#[test]
fn driver_symbol_bytes_count_live_text_closures() {
    let map = concat!(
        "# Sections:\n# Address\tSize    \tSegment\tSection\n",
        "0x1000\t0x4000\t__TEXT\t__text\n",
        "0x5000\t0x1000\t__TEXT\t__const\n",
        "# Symbols:\n# Address\tSize    \tFile  Name\n",
        "0x1000\t0x2FC0\t[  2] __RNvM_12exact_runner16apply_into_views\n",
        "0x3FC0\t0x01C0\t[  2] __RNCNvM_12exact_runner16apply_into_viewss0_0\n",
        "0x4180\t0x0010\t[  2] __RNvM_12other_runner16apply_into_views\n",
        "0x4190\t0x0200\t[  2] __RINvM_12exact_runner6retainNCNvM16apply_into_viewss1_0\n",
        "0x5000\t0x0040\t[  2] __RNvM_12exact_runner16apply_into_views\n",
        "# Dead Stripped Symbols:\n",
        "0x0000\t0x0080\t[  2] __RNvM_12exact_runner16apply_into_views\n",
    );
    let bytes = driver_symbol_bytes(map);
    assert_eq!(bytes.total, [0, 0, 13_184, 0, 0]);
    assert_eq!(bytes.view_retention, 512);
    assert_eq!(
        check_driver_selection(bytes, false, false, false),
        ["apply_into_views: 12672 B"]
    );
    assert!(check_driver_selection(
        DriverBytes {
            total: [0, 0, bytes.view_retention, 0, 0],
            ..bytes
        },
        false,
        false,
        false,
    )
    .is_empty());
}

#[cfg(target_os = "macos")]
fn check_driver_selection(bytes: DriverBytes, reply: bool, seek: bool, lists: bool) -> Vec<String> {
    // Ordinary document commits also restore their live-time records on refusal.
    let [reply_bytes, seek_bytes, settlement_bytes, _, feedback_bytes] = bytes.total;
    [
        (0, Some(reply), reply_bytes),
        (1, Some(seek), seek_bytes),
        (2, None, settlement_bytes - bytes.view_retention),
        (4, Some(lists), feedback_bytes),
    ]
    .into_iter()
    .filter_map(|(i, present, bytes)| {
        let wrong = present.map_or(!seek && bytes != 0, |present| present != (bytes != 0));
        wrong.then(|| format!("{}: {bytes} B", DRIVER_SYMBOLS[i].0))
    })
    .collect()
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "links optimized Apple session archives with the release linker"]
fn hello_session_archives_omit_unselected_reply_and_seek() {
    use std::{fs, process::Command};

    fn run(command: &mut Command) {
        let output = command.output().unwrap();
        assert!(
            output.status.success(),
            "{command:?}: {}\n{}",
            String::from_utf8_lossy(&output.stdout),
            String::from_utf8_lossy(&output.stderr)
        );
    }

    let root = crate::root();
    let target = root.join("target");
    let work = link_probe_work_dir(&target, "apple-constructor-links");
    let hello = contract::compile_path(&root.join("apps/hello/app.contract"))
        .unwrap()
        .encode();
    let reply_plan = contract::compile(
        "source read() -> number:\n  url \"https://example.test/value\"\ncomponent App:\n  resource answer = read() as shape number else empty()\n  view:\n    text `${answer}`\n",
    )
    .unwrap()
    .encode();
    let window = list_plan("");
    let seek_plan = list_plan(ROW_SEEK);
    let mut failures = Vec::new();
    for (name, package, prefix) in [
        ("fixed", "exact-apple-session", "exact_session"),
        ("fixed-transport", "exact-apple-transport", "exact_session"),
        ("captured", "exact-apple-inputs", "exact_clock_shown"),
        ("shown", "exact-apple-shown", "exact_clock_shown"),
    ] {
        let archive = device_archive(&root, &target, package);
        for (product, bytes, reply, seek) in [
            ("hello", &hello, false, false),
            ("reply", &reply_plan, true, false),
            ("window", &window, false, false),
            ("seek", &seek_plan, false, true),
        ] {
            if (name == "fixed-transport") != reply && matches!(name, "fixed" | "fixed-transport") {
                continue;
            }
            let stem = format!("{name}-{product}");
            let plan = work.join(format!("{stem}.plan"));
            let source = work.join(format!("{stem}.c"));
            let binary = work.join(&stem);
            let map = work.join(format!("{stem}.map"));
            fs::write(&plan, bytes).unwrap();
            let rows = required_rows(&required_links(bytes).unwrap());
            let (header, _) = emit(&rows, false).unwrap();
            let calls: String = rows
                .iter()
                .map(|name| format!("exact_links_{name}(links);\n"))
                .collect();
            fs::write(
                &source,
                format!("{header}\nstatic void select_links(void *links) {{\n{calls}}}\n{PROBE}"),
            )
            .unwrap();
            let constructor = if prefix == "exact_clock_shown" && rows.contains(&"lists") {
                "create_inputs"
            } else {
                "create"
            };
            let link = || {
                let mut command = Command::new("xcrun");
                command
                    .arg("clang")
                    .arg(&source)
                    .args([
                        format!("-DCREATE={prefix}_{constructor}"),
                        format!("-DTAKE={prefix}_take"),
                        format!("-DERROR={prefix}_error"),
                        format!("-DFREE={prefix}_free"),
                        format!("-Wl,-dead_strip,-map,{}", map.display()),
                    ])
                    .arg(&archive)
                    .args(["-liconv", "-o"])
                    .arg(&binary);
                command
            };
            run(&mut link());
            run(Command::new(&binary).arg(&plan));
            if let Some((replacement, missing)) = match product {
                "hello" => Some((&reply_plan, "requests")),
                "window" => Some((&seek_plan, "seek")),
                _ => None,
            } {
                fs::write(&plan, replacement).unwrap();
                let refusal = Command::new(&binary).arg(&plan).output().unwrap();
                let message = String::from_utf8_lossy(&refusal.stderr);
                let expected = format!("missing links: {missing}; supply these capability links");
                if refusal.status.code() != Some(1) || message != expected {
                    failures.push(format!(
                        "{stem} replacement: expected {expected}, got {message}"
                    ));
                }
            }
            let release_map = fs::read(&map).unwrap();
            let release_map = String::from_utf8_lossy(&release_map);
            let sizes = driver_symbol_bytes(&release_map);
            let keeper = keeper_bytes(&release_map, prefix);
            println!("{stem} keep_turns: {keeper} B");
            if keeper != 0 {
                failures.push(format!("{stem} keep_turns: expected 0 B, found {keeper} B"));
            }
            if product == "hello" || name == "fixed-transport" {
                run(&mut link().arg(format!("-DKEEP={prefix}_keep_turns")));
                let seeded = fs::read(&map).unwrap();
                let seeded = keeper_bytes(&String::from_utf8_lossy(&seeded), prefix);
                println!("{stem} keep_turns seed: {seeded} B");
                if seeded == 0 {
                    failures.push(format!("{stem} seed failed to link keep_turns"));
                }
            }
            for ((symbol, _), bytes) in DRIVER_SYMBOLS.iter().zip(sizes.total) {
                println!("{stem} {symbol}: {bytes} B");
            }
            let lists = rows.contains(&"lists");
            failures.extend(
                check_driver_selection(sizes, reply, seek, lists)
                    .into_iter()
                    .map(|s| format!("{stem} {s}")),
            );
            if reply || lists {
                let refusal = check_driver_selection(sizes, false, false, false).join(", ");
                for (selected, entry) in [(reply, 0), (seek, 1), (lists, 4)] {
                    let entry = DRIVER_SYMBOLS[entry].0;
                    if selected && !refusal.contains(entry) {
                        failures.push(format!("{stem} seed accepted without {entry}"));
                    }
                }
                println!("{stem} seed refused the extra entries: {refusal}");
            }
        }
    }
    assert!(failures.is_empty(), "{}", failures.join("\n"));
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "builds and links optimized Canvas product wrappers on macOS"]
fn canvas_product_needs_registry_rows_for_list_window_and_seek() {
    use std::{fs, process::Command};

    let root = crate::root();
    let target = root.join("target");
    let work = link_probe_work_dir(&target, "apple-canvas-links");
    fs::write(work.join("Scene.h"), exact_scene::NATIVE_C_HEADER).unwrap();
    println!("Canvas link maps: {}", work.display());
    let fixture = root.join("apple/tool/tests/canvas");
    let app = fixture.join("resident");
    let options = crate::build::Options {
        simulator: false,
        development: false,
        reference: false,
    };
    let triple = format!("{}-apple-darwin", std::env::consts::ARCH);
    let mut failures = Vec::new();
    for (configuration, source) in [
        ("clockless", app.join("app.contract")),
        ("seek-clock", fixture.join("retired-wake.contract")),
    ] {
        let out = work.join(configuration);
        let plan = contract::compile_path(&source).unwrap();
        let archive = built_archive(
            &mut options
                .canvas_archive_build(
                    &app,
                    &out,
                    &target.join("canvas-seek-archive").join(configuration),
                    &plan,
                    &triple,
                )
                .unwrap(),
            "exact-canvas-product",
        );
        let nm = Command::new("xcrun")
            .args(["nm", "--no-llvm-bc", "-gUj"])
            .arg(&archive)
            .output()
            .unwrap();
        assert!(
            nm.status.success(),
            "{configuration}: nm failed: {}",
            String::from_utf8_lossy(&nm.stderr)
        );
        let symbols = String::from_utf8(nm.stdout).unwrap();
        let deadline_exports = symbols
            .lines()
            .filter(|symbol| *symbol == "_exact_canvas_deadline")
            .count();
        let expected = usize::from(configuration == "seek-clock");
        println!("{configuration}: _exact_canvas_deadline exports={deadline_exports}");
        if deadline_exports != expected {
            failures.push(format!(
                "{configuration}: expected {expected} _exact_canvas_deadline exports, found {deadline_exports}"
            ));
        }
        for (name, rows) in [
            ("no-rows", &[][..]),
            ("lists", &["lists"][..]),
            ("lists-and-seek", &["lists", "list_seek"][..]),
        ] {
            let (header, _) = emit(rows, false).unwrap();
            let calls: String = rows
                .iter()
                .map(|name| format!("    exact_links_{name}(links);\n"))
                .collect();
            let source = out.join(format!("{name}.c"));
            let map = out.join(format!("{name}.map"));
            fs::write(
                &source,
                format!("{header}\n{CANVAS_PROBE}\n{calls}{CANVAS_CALL}"),
            )
            .unwrap();
            let output = Command::new("xcrun")
                .arg("clang")
                .arg("-I")
                .arg(root.join("apple/include"))
                .arg("-I")
                .arg(&work)
                .arg(&source)
                .arg(format!("-Wl,-dead_strip,-map,{}", map.display()))
                .arg(&archive)
                .args(["-liconv", "-o"])
                .arg(out.join(name))
                .output()
                .unwrap();
            assert!(
                output.status.success(),
                "{configuration}/{name}: {}",
                String::from_utf8_lossy(&output.stderr)
            );
            let map = fs::read(map).unwrap();
            let map = String::from_utf8_lossy(&map);
            for root in ["_exact_host_canvas_session", "_exact_links_create"] {
                assert!(
                    live_symbols(&map).any(|(_, symbol, size)| symbol == root && size != 0),
                    "{configuration}/{name}: missing live root {root}"
                );
            }
            for row in ["lists", "list_seek"] {
                let name = format!("_exact_links_{row}");
                assert_eq!(
                    live_symbols(&map).any(|(_, symbol, _)| symbol == name),
                    rows.contains(&row)
                );
            }
            let [reply, seek, into_views, undo, feedback] = driver_symbol_bytes(&map).total;
            let (windows, window_bytes) = live_symbols(&map)
                .filter(|(_, name, _)| name.contains("realize_window"))
                .fold((0, 0), |(count, bytes), (_, _, size)| {
                    (count + 1, bytes + size)
                });
            let (_, text) = text_section(&map);
            println!("{configuration}/{name}: fulfill_reported={reply} B, drive_seek={seek} B, apply_into_views={into_views} B, LiveUndo::restore={undo} B, collection_feedback_turn={feedback} B, realize_window={windows} symbols/{window_bytes} B, __TEXT,__text={text} B");
            if (seek != 0) != rows.contains(&"list_seek") {
                failures.push(format!("{configuration}/{name}: drive_seek: {seek} B"));
            }
            if (feedback != 0) != rows.contains(&"lists") {
                failures.push(format!(
                    "{configuration}/{name}: collection_feedback_turn: {feedback} B"
                ));
            }
            if (windows != 0) != rows.contains(&"lists") {
                failures.push(format!("{configuration}/{name}: realize_window: {windows} live symbols ({window_bytes} B)"));
            }
            if rows.is_empty() && reply != 0 {
                failures.push(format!(
                    "{configuration}/{name}: fulfill_reported: {reply} B"
                ));
            }
        }
    }
    assert!(failures.is_empty(), "{}", failures.join("\n"));
}

#[cfg(target_os = "macos")]
const CANVAS_PROBE: &str = r#"
#include "Canvas.h"

static void measure_text(const ExactSceneMeasureRun *runs, size_t run_count,
                         const ExactSceneMeasureParagraph *paragraph,
                         const uint8_t *bytes, size_t length, float width, ExactSceneMetrics *out) {}
static void wake(size_t context) {}
int main(void) {
    static const uint8_t plan[] = {0};
    void *links = exact_links_create();
"#;

#[cfg(target_os = "macos")]
const CANVAS_CALL: &str = r#"
    return exact_host_canvas_session(plan, sizeof(plan), 1, 390, 700, 17,
                                     measure_text, links, 1, 0, wake, wake) == NULL;
}
"#;

#[cfg(target_os = "macos")]
const PROBE: &str = r#"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

struct metrics { float width, height, baseline; };
typedef void (*measure)(const uint8_t *, size_t, float, float, struct metrics *);
extern void *CREATE(const uint8_t *, size_t, uint64_t, float, float, float, measure, void *);
extern void *TAKE(void *);
extern const uint8_t *ERROR(void *, size_t *);
extern void FREE(void *);
extern void exact_revision_release(void *);
#ifdef KEEP
extern void KEEP(void *);
#endif

static void measure_text(const uint8_t *text, size_t len, float size, float width, struct metrics *out) {
    *out = (struct metrics){size, size, size * 0.8};
}

int main(int argc, char **argv) {
    assert(argc == 2);
    FILE *plan = fopen(argv[1], "rb");
    assert(plan && fseek(plan, 0, SEEK_END) == 0);
    long size = ftell(plan);
    assert(size > 0 && fseek(plan, 0, SEEK_SET) == 0);
    uint8_t *bytes = malloc((size_t)size);
    assert(bytes && fread(bytes, 1, (size_t)size, plan) == (size_t)size);
    fclose(plan);
    void *links = exact_links_create();
    select_links(links);
    void *session = CREATE(bytes, (size_t)size, 1, 390, 700, 17, measure_text, links);
#ifdef KEEP
    KEEP(session);
#endif
    free(bytes);
    size_t len = 0;
    const uint8_t *error = ERROR(session, &len);
    if (len) {
        fwrite(error, 1, len, stderr);
        FREE(session);
        return 1;
    }
    void *revision = TAKE(session);
    assert(revision);
    exact_revision_release(revision);
    FREE(session);
}
"#;
