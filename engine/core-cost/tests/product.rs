//! Stripped arm64 macOS products, live bytes by crate and Hello's launch to
//! the first acknowledged frame. Each plan selects its own release archive.
#[cfg(target_os = "macos")]
use std::collections::BTreeMap;
#[cfg(target_os = "macos")]
use std::path::{Path, PathBuf};
#[cfg(target_os = "macos")]
use std::process::Command;

#[cfg(target_os = "macos")]
#[path = "../../core-link/tests/fixtures/products/call_steps.rs"]
mod call_steps;

#[cfg(target_os = "macos")]
#[path = "../../../tools/browser/cargo.rs"]
mod cargo_artifacts;

#[cfg(target_os = "macos")]
const WARMUPS: usize = 2;
#[cfg(target_os = "macos")]
const READINGS: usize = 5;

#[cfg(target_os = "macos")]
fn workspace() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../..")
        .canonicalize()
        .unwrap()
}

#[cfg(target_os = "macos")]
fn linked(example: &str, plan: &exact_plan::Plan, dir: &Path) -> (PathBuf, PathBuf) {
    let config = exact_macos::MacosAppConfig::defaults_for("product");
    let selected = exact_macos::build::select_for_plan(plan, &config, true);
    link_selected(example, plan, selected, dir)
}

#[cfg(target_os = "macos")]
fn link_selected(
    example: &str,
    plan: &exact_plan::Plan,
    mut selected: exact_macos::build::SelectedPlan,
    dir: &Path,
) -> (PathBuf, PathBuf) {
    // The build scripts read the AppKit links for every product. The core-link
    // fixtures and their seeds keep their checked-in runtime links.
    let links = selected.core_links(plan).unwrap();
    let flags = selected.archive_plan.product_rustflags();
    let name = match example {
        "adapter_hello" | "launch_core" => "hello",
        "adapter_list" => "list",
        "seed_calls_ceil" | "seed_calls_filter" => "product_calls",
        "seed_state_filter" => "product_state",
        _ => example.strip_suffix("_core").unwrap_or(example),
    };
    let path = dir.join(format!("{name}.links.rs"));
    if std::fs::read(&path).as_deref().ok() != Some(links.as_bytes()) {
        std::fs::write(&path, links).unwrap();
    }
    let bytes = plan.encode();
    let input = dir.join(format!("{name}.plan"));
    if std::fs::read(&input).as_deref().ok() != Some(&bytes) {
        std::fs::write(&input, bytes).unwrap();
    }
    let map = dir.join(format!("{example}.map"));
    let target = if example.ends_with("_core") {
        example.to_owned()
    } else {
        format!("cost_{example}")
    };
    let exe = cargo_artifacts::artifacts(
        Command::new(env!("CARGO"))
            .current_dir(workspace())
            .env_remove("EXACT_ORIGIN_CODE")
            .env("EXACT_CORE_LINKS", path)
            .env("CARGO_ENCODED_RUSTFLAGS", flags.join("\x1f"))
            .args(["rustc", "--release", "--quiet", "-p", "exact-core-cost"])
            // Switching rustflags in one output directory invalidates the
            // previous plan's build. Seeds share the build of their plan.
            .arg("--target-dir")
            .arg(dir.join(name))
            .args(["--example", &target])
            .args(["--message-format=json-render-diagnostics", "--", "-C"])
            .arg(format!("link-arg=-Wl,-map,{}", map.display())),
    )
    .remove(&target)
    .unwrap_or_else(|| panic!("Cargo did not report the {example} executable"));
    (map, exe)
}

/// The crate a symbol belongs to: the first crate root of a v0 or legacy mangled name.
fn crate_of(symbol: &str) -> Option<String> {
    let s = symbol.strip_prefix('_').unwrap_or(symbol);
    let digits = |t: &str| t.bytes().take_while(u8::is_ascii_digit).count();
    if let Some(rest) = s.strip_prefix("_ZN") {
        let n = digits(rest);
        let len: usize = rest[..n].parse().ok()?;
        return rest.get(n..n + len).map(str::to_owned);
    }
    let rest = s.strip_prefix("_R")?;
    let at = rest.find('C')?;
    let mut t = &rest[at + 1..];
    if let Some(after) = t.strip_prefix('s') {
        t = &after[after.find('_')? + 1..];
    }
    let n = digits(t);
    let len: usize = t[..n].parse().ok()?;
    let t = t[n..].strip_prefix('_').unwrap_or(&t[n..]);
    t.get(..len).map(str::to_owned)
}

#[cfg(target_os = "macos")]
/// Symbol bytes by crate: by the crate of the object that holds the symbol, which for a
/// generic is the crate that instantiated it; in the example's own object, by the symbol's
/// mangled crate root; outside Rust, by the library's file.
fn families(map: &str) -> BTreeMap<String, u64> {
    families_by(map, |family, _| Some(family.to_owned()))
}

#[cfg(target_os = "macos")]
/// The bytes of every symbol in a link map.
fn symbol_bytes(map: &str) -> u64 {
    families(map).values().sum()
}

#[cfg(target_os = "macos")]
/// Each crate's own code: the bytes of every symbol whose mangled crate root is that crate,
/// in whichever object holds it. A generic another crate defines, instantiated in this
/// crate's object and shared with the crates that depend on it, as a build optimized for
/// size shares it, is the defining crate's code; and a crate's function another crate's
/// object holds is still its own.
fn own_code(map: &str) -> BTreeMap<String, u64> {
    families_by(map, |_, symbol| crate_of(symbol))
}

#[cfg(target_os = "macos")]
/// Symbol bytes by the family `by` names for each symbol, given its object's family and
/// its name, leaving out the symbols it names none for.
fn families_by(map: &str, by: impl Fn(&str, &str) -> Option<String>) -> BTreeMap<String, u64> {
    let mut objects = BTreeMap::new();
    let mut out = BTreeMap::new();
    let mut section = "";
    for line in map.lines() {
        if let Some(name) = line.strip_prefix("# ").filter(|n| n.ends_with(':')) {
            section = name;
            continue;
        }
        let Some(rest) = line
            .strip_prefix('[')
            .or_else(|| line.split_once('[').map(|p| p.1))
        else {
            continue;
        };
        let Some((index, name)) = rest.split_once(']') else {
            continue;
        };
        let Ok(index) = index.trim().parse::<u32>() else {
            continue;
        };
        if section.starts_with("Object files") {
            objects.insert(index, object_crate(name.trim()));
        } else if section.starts_with("Symbols") {
            let size = line.split_whitespace().nth(1).unwrap_or("0x0");
            let size = u64::from_str_radix(size.trim_start_matches("0x"), 16).unwrap_or(0);
            let family = match objects.get(&index) {
                Some(Some(c)) => c.clone(),
                _ => crate_of(name.trim()).unwrap_or_else(|| "(example)".into()),
            };
            if let Some(family) = by(&family, name.trim()) {
                *out.entry(family).or_default() += size;
            }
        }
    }
    out
}

/// The crate an object belongs to, from `<example>-<hash>.<crate>-<hash>.…` or a library
/// file; `None` for the example's own object.
fn object_crate(path: &str) -> Option<String> {
    let file = path.rsplit('/').next().unwrap_or(path);
    if path == "linker synthesized" {
        return Some("(linker)".into());
    }
    if file.contains("compiler_builtins") {
        return Some("compiler_builtins".into());
    }
    if let Some(lib) = file.strip_suffix(".tbd") {
        return Some(lib.to_owned());
    }
    let (_, rest) = file.split_once('.')?;
    let (name, after) = rest.split_once('-')?;
    (!name.contains('.') && after.contains(".rcgu.o")).then(|| name.to_owned())
}

#[cfg(target_os = "macos")]
/// The platform's `time -l` report of one run: instructions retired by the whole process
/// and its peak footprint, with what the launcher printed.
fn timed(exe: &Path, args: &[&str]) -> (i64, i64, String) {
    let out = Command::new("/usr/bin/time")
        .arg("-l")
        .arg(exe)
        .args(args)
        .output()
        .unwrap();
    assert!(out.status.success(), "{} failed", exe.display());
    let report = String::from_utf8_lossy(&out.stderr);
    let field = |name: &str| -> i64 {
        let line = report.lines().find(|l| l.trim_end().ends_with(name));
        let line = line.unwrap_or_else(|| panic!("no {name} in {report}"));
        line.split_whitespace().next().unwrap().parse().unwrap()
    };
    let printed = String::from_utf8(out.stdout).unwrap();
    (
        field("instructions retired"),
        field("peak memory footprint"),
        printed,
    )
}

#[cfg(target_os = "macos")]
/// Launch readings after warm-ups: `main` to the acknowledged first frame with the engine
/// alive, and the whole process (which destroys nothing) above a run that returns at
/// once, in instructions and peak footprint.
fn launch(exe: &Path) -> serde_json::Value {
    let mut main = vec![];
    let mut ns = vec![];
    let mut whole = vec![];
    let mut peak = vec![];
    let mut base = vec![];
    let mut base_peak = vec![];
    for i in 0..WARMUPS + READINGS {
        let (instructions, footprint, printed) = timed(exe, &[]);
        let (empty, empty_peak, _) = timed(exe, &["baseline"]);
        if i < WARMUPS {
            continue;
        }
        let r: serde_json::Value = serde_json::from_str(printed.trim()).unwrap();
        main.push(r["engine_instructions"].as_i64().unwrap());
        ns.push(r["main_to_frame_ns"].as_i64().unwrap());
        whole.push(instructions);
        peak.push(footprint);
        base.push(empty);
        base_peak.push(empty_peak);
    }
    let range = |mut v: Vec<i64>| {
        v.sort_unstable();
        serde_json::json!({"min": v[0], "median": v[v.len() / 2], "max": v[v.len() - 1]})
    };
    // A noisy baseline can exceed its paired launch. Keep the signed difference.
    let above: Vec<i64> = whole.iter().zip(&base).map(|(a, b)| a - b).collect();
    let peak_above: Vec<i64> = peak.iter().zip(&base_peak).map(|(a, b)| a - b).collect();
    serde_json::json!({
        "main_to_frame_instructions": range(main),
        "main_to_frame_ns": range(ns),
        "process_instructions": range(whole),
        "process_instructions_above_baseline": range(above),
        "peak_footprint": range(peak),
        "peak_footprint_above_baseline": range(peak_above),
    })
}

#[cfg(target_os = "macos")]
/// The solvers a plan selects, as mangled path segments, which v0 and legacy names
/// share, each with the core products whose plans use it: flex, and the button frame of
/// a pressable without a destination.
const SELECTED: [(&str, &[&str]); 2] = [
    (
        "17exact_layout_flex",
        &["notes_core", "product_flex", "rows_core"],
    ),
    ("11ButtonFrame", &["notes_core"]),
];

#[cfg(target_os = "macos")]
/// The crates of a router's code, by the link map's rows, which only a routed plan's
/// product holds: the route table and the core's route links. A product without a router
/// holds of the location crate only the refusal record every open returns.
const ROUTE_CODE: [&str; 2] = ["exact_route", "exact_core_route"];

#[cfg(target_os = "macos")]
/// The bytes of the calls product's symbols over the state product's, as measured on arm64
/// macOS: the steps of the functions its plan calls and the bodies they reach. A file's
/// length moves by whole 16 KiB pages, so it hides a small step or charges a page for it.
const CALLS_OVER_STATE: u64 = 48_128;

#[cfg(target_os = "macos")]
fn calls_fit(bytes_over_state: u64) -> bool {
    bytes_over_state <= CALLS_OVER_STATE
}

#[cfg(target_os = "macos")]
/// The plan a core product was linked for.
fn plan_of(example: &str) -> exact_plan::Plan {
    let fixtures = workspace().join("engine/core-link/tests/fixtures");
    let source = |path: &str| std::fs::read_to_string(fixtures.join(path)).unwrap();
    let bytes = match example {
        "hello_core" | "adapter_hello" => {
            include_bytes!(concat!(env!("OUT_DIR"), "/hello.plan")).to_vec()
        }
        "adapter_list" => contract::compile(include_str!(
            "../../core-products/fixtures/list-product.contract"
        ))
        .unwrap()
        .encode(),
        "rows_core" => include_bytes!(concat!(env!("OUT_DIR"), "/rows.plan")).to_vec(),
        "notes_core" => include_bytes!(concat!(env!("OUT_DIR"), "/notes.plan")).to_vec(),
        "product_state" => contract::compile(&source("state.contract"))
            .unwrap()
            .encode(),
        _ => {
            let name = example.strip_prefix("product_").unwrap();
            let source = source(&format!("products/{name}.contract"));
            contract::compile(&source).unwrap().encode()
        }
    };
    exact_plan::Plan::decode(&bytes).unwrap()
}

#[cfg(target_os = "macos")]
fn step_symbol(module: &str, name: &str) -> String {
    format!(
        "15exact_core_eval{}{module}{}{name}",
        module.len(),
        name.len()
    )
}

#[cfg(target_os = "macos")]
/// Every selected family a product holds that its plan does not use, every used one it
/// lacks, and the same for each step of the evaluator against the steps the plan's bodies
/// use.
fn selected_refusals(example: &str, plan: &exact_plan::Plan, map: &str) -> Vec<String> {
    let mut out = Vec::new();
    for (family, users) in SELECTED {
        let used = users.contains(&example);
        if map.contains(family) != used {
            out.push(format!("{example}: {family} held {}, used {used}", !used));
        }
    }
    let held = |step: &call_steps::Step| {
        step.modules()
            .iter()
            .any(|module| map.contains(&step_symbol(module, step.name)))
    };
    out.extend(call_steps::refusals(example, plan, held));
    out
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "builds release products on arm64 macOS"]
fn a_product_holding_the_step_of_a_function_no_plan_calls_is_refused() {
    let dir = workspace().join("target/core-cost");
    std::fs::create_dir_all(&dir).unwrap();
    let plan = plan_of("product_calls");
    let (map, _) = linked("seed_calls_ceil", &plan, &dir);
    let map = std::fs::read(map).unwrap();
    let map = String::from_utf8_lossy(&map);
    // Charge the step's live symbol bytes to a product exactly at the limit, so the seed
    // always tests the boundary.
    let ceil = step_symbol("calls", "ceil");
    let sizes = families_by(&map, |_, name| name.contains(&ceil).then(|| ceil.clone()));
    let bytes = sizes.get(&ceil).copied().unwrap_or_default();
    println!("PRODUCT unused ceil: {bytes} B");
    assert!(calls_fit(CALLS_OVER_STATE));
    assert!(
        !calls_fit(CALLS_OVER_STATE + bytes),
        "ceil added {bytes} B at the limit"
    );

    let refused = selected_refusals("product_calls", &plan, &map);
    assert_eq!(
        refused,
        ["product_calls holds the step of `ceil`, which its plan does not call"]
    );
}

#[cfg(target_os = "macos")]
/// A step held by both products is not hidden by the bytes between them. With the
/// `filter` step, which neither plan uses, held by the calls product and by the state
/// product alike, the calls product's bytes over the state product's are within their
/// ratchet, and each product is refused by that step against its own plan.
#[test]
#[ignore = "builds release products on arm64 macOS"]
fn a_step_held_by_both_products_is_refused_in_each() {
    let dir = workspace().join("target/core-cost");
    std::fs::create_dir_all(&dir).unwrap();
    let mut bytes = Vec::new();
    for (seeded, product) in [
        ("seed_state_filter", "product_state"),
        ("seed_calls_filter", "product_calls"),
    ] {
        let plan = plan_of(product);
        let (map, _) = linked(seeded, &plan, &dir);
        let map = std::fs::read(map).unwrap();
        let map = String::from_utf8_lossy(&map);
        let refused = selected_refusals(product, &plan, &map);
        assert_eq!(
            refused,
            [format!(
                "{product} holds the step of opcode `Filter`, which its plan does not use"
            )]
        );
        bytes.push(symbol_bytes(&map));
    }
    let over = bytes[1] - bytes[0];
    println!("PRODUCT seeded calls over seeded state: {over} B");
    assert!(calls_fit(over), "{over} B");
}

#[cfg(target_os = "macos")]
/// Round the stripped executable up to a 16 KiB page.
const HELLO_BYTES: u64 = 950_272;

#[cfg(target_os = "macos")]
#[test]
#[ignore = "links a release product on arm64 macOS"]
fn a_literal_label_with_the_general_scene_exceeds_the_bound() {
    let dir = workspace().join("target/core-cost/general");
    std::fs::create_dir_all(&dir).unwrap();
    let plan = plan_of("hello_core");
    let config = exact_macos::MacosAppConfig::defaults_for("product");
    let mut selected = exact_macos::build::select_for_plan(&plan, &config, true);
    assert!(selected.archive_plan.text_root);
    selected.archive_plan.text_root = false;
    let (_, exe) = link_selected("hello_core", &plan, selected, &dir);
    let bytes = exe.metadata().unwrap().len();
    println!("PRODUCT Hello with the general scene: {bytes} B");
    assert!(bytes > HELLO_BYTES, "general scene fits in {bytes} B");
}

#[cfg(target_os = "macos")]
const PRODUCTS: [&str; 9] = [
    "hello_core",
    "adapter_hello",
    "product_flex",
    "product_scroll",
    "rows_core",
    "product_state",
    "product_calls",
    "notes_core",
    "adapter_list",
];

#[cfg(target_os = "macos")]
fn routes_and_window_rendering_follow_the_plan(example: &str, map: &str) {
    // The linker can fold constant Sole callbacks into identical keyed-row
    // methods. Count the two render methods, which only windows use.
    let code = families_by(map, |_, symbol| {
        if symbol.contains("15exact_core_plan5state4list") {
            if symbol.contains("4List6render") {
                return Some("List::render".into());
            }
            if symbol.contains("5Sites") && symbol.contains("4Sole6render") {
                return Some("Sites::render".into());
            }
        }
        crate_of(symbol)
    });

    for family in ROUTE_CODE
        .into_iter()
        .chain(["List::render", "Sites::render"])
    {
        let selected = if ROUTE_CODE.contains(&family) {
            example == "notes_core"
        } else {
            example == "adapter_list"
        };
        let held = code.get(family).copied().unwrap_or_default();
        assert_eq!(held > 0, selected, "{example}: {family} {held} B");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "builds and runs release products on arm64 macOS"]
fn hello_and_text_free_products_on_both_engines() {
    assert!(
        cfg!(all(target_os = "macos", target_arch = "aarch64")),
        "the product readings are arm64 macOS executables; run on that host"
    );
    let dir = workspace().join("target/core-cost");
    std::fs::create_dir_all(&dir).unwrap();
    let mut product_bytes = BTreeMap::new();
    for example in PRODUCTS {
        let plan = plan_of(example);
        let (map, exe) = linked(example, &plan, &dir);
        let map = std::fs::read(map).unwrap();
        // A map can hold symbol names that are not UTF-8; their bytes still count.
        let map = String::from_utf8_lossy(&map);
        let bytes = exe.metadata().unwrap().len();
        product_bytes.insert(example, symbol_bytes(&map));
        let mut by: Vec<_> = families(&map).into_iter().collect();
        by.sort_by_key(|f| std::cmp::Reverse(f.1));
        let launch = (example == "hello_core").then(|| {
            let (_, launcher) = linked("launch_core", &plan, &dir);
            launch(&launcher)
        });
        let line = serde_json::json!({"product": example, "stripped_bytes": bytes,
            "families": by, "launch": launch});
        println!("PRODUCT {line}");
        routes_and_window_rendering_follow_the_plan(example, &map);
        if example == "adapter_list" {
            continue;
        }
        let refused = selected_refusals(example, &plan, &map);
        assert!(refused.is_empty(), "{refused:#?}");
        if matches!(example, "hello_core" | "adapter_hello") {
            let own = own_code(&map);
            for family in ["exact_layout_block", "exact_markdown", "exact_color"] {
                assert_eq!(own.get(family), None, "{example} links {family}");
            }
        }
        // The leaf crate of the roster's bodies is held only by a product that calls one.
        let leaf = by.iter().any(|f| f.0 == "exact_stdlib");
        assert_eq!(leaf, example == "product_calls", "{example}: exact_stdlib");
        if example == "hello_core" {
            assert!(
                bytes <= HELLO_BYTES,
                "hello on the core is {bytes} B, over {HELLO_BYTES} B"
            );
        }
    }
    // What the calls product pays for its functions is a ratchet.
    let over = product_bytes["product_calls"] - product_bytes["product_state"];
    println!("PRODUCT calls over state: {over} B");
    assert!(
        calls_fit(over),
        "the calls product is {over} B over the state product, above {CALLS_OVER_STATE} B"
    );
}

#[test]
fn a_mangled_name_names_its_crate() {
    let v0 = "__RNvMs_Cs806MvEgis8r_10exact_coreNtB5_11CoreSession3run";
    assert_eq!(crate_of(v0).as_deref(), Some("exact_core"));
    let legacy = "__ZN12exact_kernel5style4test17h0123456789abcdefE";
    assert_eq!(crate_of(legacy).as_deref(), Some("exact_kernel"));
    assert_eq!(crate_of("_memcpy"), None);
    let object = "/t/hello-0a.exact_core-1b2c3d4e5f607182.exact_core.4f-cgu.0.rcgu.o.rcgu.o";
    assert_eq!(object_crate(object).as_deref(), Some("exact_core"));
    assert_eq!(object_crate("/t/hello-0a.hello.4f-cgu.0.rcgu.o"), None);
}

/// A crate's own code leaves out a generic of another crate's that its object holds, and
/// keeps its own functions.
#[cfg(target_os = "macos")]
#[test]
fn a_shared_generic_is_not_its_instantiating_crates_code() {
    let map = "# Object files:\n\
        [  1] /t/rows-0a.exact_route-1b2c.exact_route.4f-cgu.0.rcgu.o.rcgu.o\n\
        # Symbols:\n\
        0x1\t0x00000060\t[  1] __RNvMs3_NtCs6SjEax68zxx_5alloc7raw_vecINtB5_6RawVecTNtNtB7_6string6StringBN_EE8grow_oneCsgUpUeexekfW_11exact_route\n";
    assert_eq!(families(map).get("exact_route"), Some(&0x60));
    assert_eq!(own_code(map).get("exact_route"), None);
    let routed = format!("{map}0x2\t0x00000010\t[  1] __RNvCsgUpUeexekfW_11exact_route2go\n");
    assert_eq!(own_code(&routed).get("exact_route"), Some(&0x10));
}

/// A route crate's function that another crate's object holds is still the route crate's
/// own code.
#[cfg(target_os = "macos")]
#[test]
fn a_route_symbol_in_another_crates_object_is_route_code() {
    let map = "# Object files:\n\
        [  1] /t/rows-0a.exact_core_engine-1b2c.exact_core_engine.4f-cgu.0.rcgu.o.rcgu.o\n\
        # Symbols:\n\
        0x1\t0x00000020\t[  1] __RNvCsgUpUeexekfW_11exact_route2go\n";
    assert_eq!(own_code(map).get("exact_route"), Some(&0x20));
    assert_eq!(own_code(map).get("exact_core_engine"), None);
}
