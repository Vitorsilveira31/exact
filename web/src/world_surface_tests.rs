use super::*;
use crate::{build_record::Recording, Build, Measure};
use std::fs;

const APP: &str = "component App:
  state level = 1
  view:
    column:
      canvas surface=meter(level=level, name=\"a\") height=80
";
const MANIFEST: &str =
    r#"{"app":{"id":"dev.exact.meter","name":"Meter"},"surfaces":{"a":"x::Y","meter":"m::Meter"}}"#;

fn compile(
    app: &Path,
    rows: &BTreeMap<String, String>,
    _plan: &exact_plan::Plan,
    _map: &contract::SourceMap,
) -> Module {
    assert_eq!(rows["meter"], "m::Meter");
    // A second call in one build fails.
    let first = fs::create_dir(app.join("compiled")).map_err(|e| e.to_string());
    Module {
        files: first.map(|()| [("surface.wasm".into(), b"compiled".to_vec())].into()),
        sources: vec![app.join("lib.rs")],
    }
}
fn refused(
    _: &Path,
    _: &BTreeMap<String, String>,
    _: &exact_plan::Plan,
    _: &contract::SourceMap,
) -> Module {
    Module {
        files: Err("m PIPELINES[0], bar.wgsl:3: no such type".into()),
        sources: Vec::new(),
    }
}

/// The page and the published files, or the first finding's message.
fn build(manifest: &str, contract: &str, compile: Compile) -> Result<(String, Files), String> {
    build_with(manifest, contract, compile, |options, recording| {
        crate::build_recorded_with_measure(options, Some(recording), Measure::RawOnly)
    })
}
fn build_with(
    manifest: &str,
    contract: &str,
    compile: Compile,
    publish: impl FnOnce(&Build, &Recording<'_>) -> exact_op::Envelope,
) -> Result<(String, Files), String> {
    let temp = tempfile::tempdir().unwrap();
    let (app, out) = (temp.path().join("app"), temp.path().join("out"));
    fs::create_dir_all(&app).unwrap();
    fs::write(app.join("app.json"), manifest).unwrap();
    fs::write(app.join("app.contract"), contract).unwrap();
    fs::write(app.join("lib.rs"), "").unwrap();
    let options = Build {
        app,
        out: out.clone(),
        development: false,
        fragment: None,
    };
    let recording = Recording {
        toolchain: "test",
        previous: None,
        app_source_maps: false,
        surfaces: Some(compile),
    };
    let built = publish(&options, &recording);
    if let Some(finding) = built.findings.into_iter().next() {
        return Err(finding.message);
    }
    let mut files = Files::new();
    for row in built.result["files"].as_array().unwrap() {
        let name = row["file"].as_str().unwrap();
        files.insert(name.into(), fs::read(out.join(name)).unwrap());
    }
    let page = String::from_utf8(files["index.html"].clone()).unwrap();
    Ok((page, files))
}

#[test]
fn a_canvas_says_which_surface_it_is_and_what_it_sends() {
    let (page, files) = build(MANIFEST, APP, compile).unwrap();
    let options =
        r#"{\"args\":[[\"level\",\"number\"],[\"name\",\"string\"]],\"fonts\":[],\"row\":1}"#;
    assert!(page.contains(options), "{page}");
    assert!(page.contains("worldValues:JSON.stringify("), "{page}");
    let module = files.keys().find(|name| name.ends_with("/surface.wasm"));
    let folder = module.unwrap().strip_suffix("surface.wasm").unwrap();
    for file in [
        "embed.mjs",
        "worker.mjs",
        "glyphs.mjs",
        "ring.mjs",
        "shared/replies.mjs",
    ] {
        assert!(files.contains_key(&format!("{folder}{file}")), "{file}");
    }
    assert!(page.contains(&format!("/{folder}embed.mjs")), "{page}");
}

#[test]
fn a_canvas_keeps_every_gesture_unless_its_node_leaves_some_to_the_page() {
    let (page, _) = build(MANIFEST, APP, compile).unwrap();
    assert!(page.contains("touch-action:none") && !page.contains("touch-action:inherit"));
    let leaves = APP.replace("height=80", "height=80 touch-action=\"pan-y\"");
    let (page, _) = build(MANIFEST, &leaves, compile).unwrap();
    assert!(page.contains("touch-action:inherit") && !page.contains("touch-action:none"));
}

#[test]
fn a_colour_is_in_the_style_of_its_canvas_and_not_among_the_live_values() {
    let paints = APP.replace("name=\"a\"", "ink=color(\"light-dark(#fff, #0008)\")");
    let (page, _) = build(MANIFEST, &paints, compile).unwrap();
    let style = "--exact-surface-1:color(from light-dark(#ffffffff, #00000088) srgb r g b / alpha);transition:--exact-surface-1 1ms step-start;";
    assert!(page.contains(style), "{page}");
    assert!(page.contains(r#"[\"ink\",\"color\"]"#), "{page}");
    assert!(!page.contains("#0008"), "{page}");
    let (plain, _) = build(MANIFEST, APP, compile).unwrap();
    assert!(!plain.contains("--exact-surface-"), "{plain}");

    let game = r#"{"app":{"id":"dev.exact.meter","name":"Meter"}}"#;
    let why = build(game, &paints, compile).unwrap_err();
    assert!(why.contains("surface \"meter\" takes no color(…)"), "{why}");
}

#[test]
fn a_colour_of_a_canvas_alone_gives_the_page_its_scheme() {
    for (args, follows) in [
        ("level=level, ink=color(\"light-dark(#fff, #000)\")", true),
        ("ink=color(\"-exact-label\")", true),
        ("ink=color(\"Canvas\")", true),
        ("ink=color(\"#fff\")", false),
    ] {
        let paints = APP.replace("level=level, name=\"a\"", args);
        let shown = paints.replace("      canvas", "      if level > 1:\n        canvas");
        for source in [paints, shown] {
            let (page, _) = build(MANIFEST, &source, compile).unwrap();
            let scheme = page.contains("color-scheme:light dark");
            assert_eq!(scheme, follows, "{source}{page}");
        }
    }
}

#[test]
fn a_token_that_follows_a_mode_or_a_dial_is_refused_for_a_canvas() {
    const WHY: &str = "names a token that follows a mode or a dial";
    let paints = APP.replace("name=\"a\"", "ink=color(\"board.dot\")");
    for design in [
        "forma t\n\naxes\n  density = cozy | compact\n\ntheme\n  board.dot = #336699\n    when density=compact: #112233\n",
        "forma t\n\ndials\n  hue: number = 295 in 0..360 step=1 runtime\n\ntheme\n  board.dot = oklch(0.8 0.15 hue)\n",
    ] {
        let temp = tempfile::tempdir().unwrap();
        fs::write(temp.path().join("app.json"), MANIFEST).unwrap();
        fs::write(temp.path().join("app.contract"), &paints).unwrap();
        fs::write(temp.path().join("app.forma"), design).unwrap();
        let entry = temp.path().join("app.contract");
        let findings = crate::check_source(&entry, &paints);
        let built = crate::build(&Build {
            app: temp.path().into(),
            out: temp.path().join("out"),
            development: false,
            fragment: None,
        });
        for found in [findings, built.findings] {
            let refused = found.iter().any(|f| f.message.contains(WHY));
            assert!(refused, "{design}{found:?}");
        }
    }
}

#[test]
fn an_app_that_mounts_no_surface_compiles_none_and_keeps_its_page() {
    let plain = "component App:\n  view:\n    text \"Hello\"\n";
    let without = r#"{"app":{"id":"dev.exact.meter","name":"Meter"}}"#;
    let (with, without) = (
        build(MANIFEST, plain, refused).unwrap(),
        build(without, plain, refused).unwrap(),
    );
    assert_eq!(with, without);
}

#[test]
fn a_build_names_what_the_author_can_correct() {
    let read = "component App:\n  resource seen = exactSurface(\"meter\") as shape Seen\n  view:\n    column:\n      canvas surface=meter() height=8\n      canvas surface=meter() height=8\n      text `${seen.n}`\ntype Seen = {\n  n: number,\n}\n";
    for (contract, compile, expected) in [
        (
            APP,
            refused as Compile,
            "m PIPELINES[0], bar.wgsl:3: no such type",
        ),
        (
            &APP.replace("meter(", "metre("),
            compile,
            "surface \"metre\" has no drawer. Name its Rust type under \"surfaces\" in app.json.",
        ),
        (read, compile, "one canvas outside a repeated region"),
    ] {
        let why = build(MANIFEST, contract, compile).unwrap_err();
        assert!(why.contains(expected), "{why}");
    }
}

#[test]
fn a_name_in_surfaces_and_in_worlds_is_refused_where_no_canvas_uses_it() {
    let both = MANIFEST.replace("\"surfaces\"", "\"worlds\":{\"a\":\"game\"},\"surfaces\"");
    let why = build(&both, APP, compile).unwrap_err();
    assert_eq!(why, "\"a\" is in \"surfaces\" and in \"worlds\". Keep one.");
}

#[test]
fn the_canvas_of_a_game_takes_arguments_only_where_its_page_reads_them() {
    let game = |more: &str, args: &str| {
        let manifest = format!(
            r#"{{"app":{{"id":"dev.exact.meter","name":"Meter"}},"worlds":{{"garden":"game"}}{more}}}"#
        );
        let source =
            format!("component App:\n  view:\n    canvas surface=garden({args}) height=80\n");
        build(&manifest, &source, compile).map(drop)
    };
    game("", "").unwrap();
    assert_eq!(game("", "seed=7").unwrap_err(), "surface \"garden\" is a game, which takes no arguments. Write surface=garden(), and send each value with postMessage(text, \"garden\").");
    // A built game starts with them. This one is missing its files.
    let built = r#","web_worlds":{"garden":{"dir":"built"}}"#;
    let why = game(built, "seed=7").unwrap_err();
    assert!(why.contains("World garden: built"), "{why}");
}

#[test]
fn a_module_for_another_page_holds_no_surface() {
    let embed = |options: &Build, recording: &Recording<'_>| {
        crate::build_recorded_embed(options, &Default::default(), Some(recording))
    };
    let why = build_with(MANIFEST, APP, compile, embed).unwrap_err();
    let expected = "surface \"meter\": a surface needs a live standalone document";
    assert!(why.contains(expected), "{why}");
}

#[test]
fn a_page_with_a_canvas_always_has_a_script_and_its_scheme() {
    let source = r##"routes nav:
  home "/" render=build
  about "/about" render=build
component App:
  view:
    column:
      if top(nav).name == "home":
        canvas surface=meter(ink=color("light-dark(#fff, #000)")) height=80
        link "About" href="/about"
      if top(nav).name == "about":
        link "Home" href="/"
"##;
    let (home, files) = build(MANIFEST, source, compile).unwrap();
    let about = std::str::from_utf8(&files["about/index.html"]).unwrap();
    // The page without the canvas can open the one with it.
    for page in [&home, about] {
        assert!(page.contains("--exact-surface-0:"), "{page}");
        assert!(page.contains("<script"), "{page}");
        assert!(page.contains("color-scheme:light dark"), "{page}");
    }
}
