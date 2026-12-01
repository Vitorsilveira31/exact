//! Snapshot tree emission tests for Android widget rendering.
use exact_painted::snapshot::{render, Entry};
use serde_json::{json, Value};

fn compile_widget(kind: &str, src: &str, preview: Value) -> Vec<u8> {
    let widget = contract::Widget {
        requires_secrets: false,
        kind: kind.into(),
        title: None,
        description: None,
        families: vec!["systemMedium".into()],
        watch_families: vec![],
        component: "Card".into(),
        props: "Props".into(),
        refresh: "refresh".into(),
        preview,
        configuration: None,
    };
    contract::snapshot::compile(src, &widget).unwrap().encode()
}

fn render_envelope(plan: &[u8], kind: &str, size: (f32, f32)) -> Value {
    let entry = Entry {
        plan,
        kind,
        props: None,
        configuration: None,
    };
    let text = render(entry, || (), std::path::Path::new("."), &[size], 0.0, 1.0).unwrap();
    serde_json::from_str(&text).unwrap()
}

#[test]
fn box_paint_emits_gradients_elliptical_radii_styled_borders_and_clip_path() {
    let src = r#"shape Props
  title: string
component Card
  props
    title: string
  view
    column gap=6
      view width=100 height=40 background-image="linear-gradient(90deg, #ff0000, #0000ff)" border-top-left-radius=12 border-bottom-right-radius=4 border="2px dashed #112233"
      view width=60 height=40 background-image="radial-gradient(circle at center, #00ff00, transparent)" clip-path="polygon(50% 0%, 100% 100%, 0% 100%)"
      view width=60 height=20 background-image="linear-gradient(180deg, AccentColor, transparent)" border="1px dotted #445566" border-radius=8
"#;
    let plan = compile_widget("paint", src, json!({"title": "ok"}));
    let envelope = render_envelope(&plan, "paint", (200.0, 200.0));
    let root = &envelope["sizes"][0]["root"];
    let children = root["children"].as_array().unwrap();
    assert_eq!(children.len(), 3);

    // First box: linear gradient, unequal radii, uniform dashed border.
    let first = &children[0];
    assert!(first.get("picture").is_none(), "no refusal tag: {first}");
    let grads = first["gradients"].as_array().unwrap();
    assert_eq!(grads[0]["kind"], "linear");
    assert_eq!(grads[0]["stops"].as_array().unwrap().len(), 2);
    let radii = first["radii"].as_array().unwrap();
    assert_eq!(radii[0][0], 12.0);
    assert_eq!(radii[2][0], 4.0);
    assert_eq!(first["border"]["style"], "dashed");
    assert_eq!(first["border"]["width"], 2.0);

    // Second box: radial gradient and resolved clipPath triangle.
    let second = &children[1];
    assert_eq!(second["gradients"][0]["kind"], "radial");
    let ops = second["clipPath"]["ops"].as_array().unwrap();
    assert!(ops.len() >= 4, "{second}");
    assert_eq!(ops[0][0], "M");

    // Third box: role-color gradient and uniform dotted border.
    let third = &children[2];
    assert_eq!(third["gradients"][0]["kind"], "linear");
    assert!(third["gradients"][0]["stops"][0]["color"]["m"].is_number());
    assert_eq!(third["border"]["style"], "dotted");
    assert_eq!(third["border"]["width"], 1.0);
    assert_eq!(third["radius"], 8.0);
}

#[test]
fn symbols_progress_modes_text_decorations_families_and_privacy_are_emitted() {
    let src = r#"shape Props
  title: string
component Card
  props
    title: string
  view
    column gap=4 data-privacy="public"
      image "symbol:star" width=24 height=24 color="AccentColor"
      image "assets/cover.png" width=40 height=30 border-radius="50%" object-fit="cover"
      progress aria-label="Busy"
      progress value=0.6 max=1 width=40 height=40 border-radius="50%" aria-label="Ring"
      progress start=1787914800000 end=1787915400000 aria-label="Interval"
      text title font-family="monospace" text-decoration="underline line-through" letter-spacing=2
"#;
    let plan = compile_widget("rich", src, json!({"title": "Code"}));
    let envelope = render_envelope(&plan, "rich", (200.0, 200.0));
    let root = &envelope["sizes"][0]["root"];
    assert_eq!(root["privacy"], "public", "{root}");
    let children = root["children"].as_array().unwrap();

    // Symbol image with resolved Material vector paths.
    let sym = &children[0]["image"];
    assert_eq!(sym["src"], "symbol:star");
    assert!(
        sym["symbol"]["paths"]
            .as_array()
            .is_some_and(|p| !p.is_empty()),
        "{sym}"
    );
    assert!(sym["color"].get("m").is_some(), "{sym}");

    // Raster image with content box, position, and elliptical content radii.
    let raster = &children[1]["image"];
    assert_eq!(raster["src"], "assets/cover.png");
    assert_eq!(raster["fit"], "cover");
    assert!(raster["contentRadii"].as_array().is_some(), "{raster}");

    // Indeterminate, circular ring, and interval progress modes.
    assert_eq!(children[2]["progress"]["indeterminate"], true);
    assert_eq!(children[3]["progress"]["circular"], true);
    assert_eq!(children[4]["progress"]["start"], 1_787_914_800_000.0);
    assert_eq!(children[4]["progress"]["end"], 1_787_915_400_000.0);

    // Monospace text with underline, strikethrough and letter-spacing.
    let run = &children[5]["lines"][0]["runs"][0];
    assert_eq!(run["family"], "monospace");
    assert_eq!(run["underline"], true);
    assert_eq!(run["strike"], true);
    assert_eq!(run["letterSpacing"], 2.0);
}

#[test]
fn serif_time_alignment_clip_opacity_and_app_id_are_emitted() {
    let src = r#"shape Props
  at: number
component Card
  props
    at: number
  view
    column gap=4 opacity=0.6 overflow="hidden"
      time datetime=at format="countdown" text-align="end" font-family="serif"
      column text-decoration="underline"
        text "Inherited" font-family="serif"
"#;
    let mut decoded = {
        let widget = contract::Widget {
            requires_secrets: false,
            kind: "time".into(),
            title: None,
            description: None,
            families: vec!["systemMedium".into()],
            watch_families: vec![],
            component: "Card".into(),
            props: "Props".into(),
            refresh: "refresh".into(),
            preview: json!({"at": 60_000.0}),
            configuration: None,
        };
        contract::snapshot::compile(src, &widget).unwrap()
    };
    decoded.app_id = "dev.exact.test".into();
    let plan = decoded.encode();
    let envelope = render_envelope(&plan, "time", (200.0, 200.0));
    assert_eq!(envelope["appId"], "dev.exact.test");
    let root = &envelope["sizes"][0]["root"];
    assert_eq!(root["clip"], true);
    assert_eq!(root["opacity"], 0.6);
    let children = root["children"].as_array().unwrap();
    assert_eq!(children[0]["time"]["align"], "end");
    assert_eq!(children[0]["time"]["format"], "countdown");
    let run = &children[1]["children"][0]["lines"][0]["runs"][0];
    assert_eq!(run["family"], "serif");
    assert_eq!(run["underline"], true);
}

#[test]
fn delivered_cohort_loads_atomically_and_rejects_partial_or_traversal() {
    let dir = std::env::temp_dir().join(format!("exact-widget-cohort-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(dir.join("plans")).unwrap();
    std::fs::write(dir.join("plans/card.plan"), b"plan-bytes").unwrap();

    // Rust-only entry (needs_module = false) succeeds with just the plan.
    let rust_only = exact_painted::snapshot::load_delivered_cohort(&dir, "card", false).unwrap();
    assert_eq!(rust_only.plan, b"plan-bytes");
    assert!(rust_only.module().is_none());

    // TypeScript entry refuses partial cohort when module pair is missing.
    assert!(exact_painted::snapshot::load_delivered_cohort(&dir, "card", true).is_none());

    // Path traversal kinds are always refused.
    assert!(exact_painted::snapshot::load_delivered_cohort(&dir, "../card", false).is_none());

    // Once both halves of the TypeScript module exist, both cohort and metadata-only plan loader succeed.
    std::fs::create_dir_all(dir.join("typescript")).unwrap();
    std::fs::write(dir.join("typescript/app.module.json"), r#"{"id":"m"}"#).unwrap();
    std::fs::write(dir.join("typescript/app.hbc"), b"hbc-bytes").unwrap();
    let full = exact_painted::snapshot::load_delivered_cohort(&dir, "card", true).unwrap();
    let module = full.module().unwrap();
    assert_eq!(module.receipt, r#"{"id":"m"}"#);
    assert_eq!(module.bytecode, b"hbc-bytes");
    assert_eq!(
        exact_painted::snapshot::load_delivered_plan(&dir, "card", true).unwrap(),
        b"plan-bytes"
    );

    // A Rust-module directory refuses mixing an OTA plan with embedded Rust `$data`.
    std::fs::create_dir_all(dir.join("rust")).unwrap();
    assert!(exact_painted::snapshot::load_delivered_cohort(&dir, "card", false).is_none());
    assert!(exact_painted::snapshot::load_delivered_plan(&dir, "card", false).is_none());

    let _ = std::fs::remove_dir_all(&dir);
}

#[test]
fn widget_state_dir_records_store_revisions_and_generation_updates() {
    let dir = std::env::temp_dir().join(format!("exact-widget-state-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);

    exact_painted::snapshot::note_widget_store_write_in(&dir);
    assert_eq!(
        std::fs::read_to_string(dir.join("store-generation")).unwrap(),
        "1"
    );
    exact_painted::snapshot::note_widget_store_write_in(&dir);
    assert_eq!(
        std::fs::read_to_string(dir.join("store-generation")).unwrap(),
        "2"
    );

    let gen_dir = dir.join("gen-a");
    exact_painted::snapshot::publish_widget_generation_in(&dir, Some(&gen_dir), "42-999");
    let published: Value =
        serde_json::from_str(&std::fs::read_to_string(dir.join("generation.json")).unwrap())
            .unwrap();
    assert_eq!(published["dir"], gen_dir.to_string_lossy().as_ref());
    assert_eq!(published["apk"], "42-999");

    exact_painted::snapshot::publish_widget_generation_in(&dir, None, "42-999");
    assert!(!dir.join("generation.json").exists());

    let _ = std::fs::remove_dir_all(&dir);
}
