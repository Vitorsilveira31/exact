#[path = "build_bundle_tests.rs"]
mod bundle;
#[path = "relay_tests.rs"]
mod relay;
use super::compiler_work_dir;
use std::{fs, os::unix::fs::symlink};

#[test]
fn quit_drains_only_providers_with_rust_streams() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let module = app.join("modules/meter");
    fs::create_dir_all(module.join("rust")).unwrap();
    fs::write(module.join("rust/lib.rs"), "").unwrap();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"name":"Meter","id":"org.example.meter"},"packages":["local/meter"]}"#,
    )
    .unwrap();
    fs::write(
        app.join("app.contract"),
        r#"use read from "local/meter"
component App:
  mutation answer as shape string
  action start:
    send answer = read(label="a")
  view:
    button "Read" press=start
"#,
    )
    .unwrap();
    for streams in [false, true] {
        let mut declaration = String::from("module:\n  async read(label: string) -> string\n");
        if streams {
            declaration.push_str("  stream newest: number latest-value\n");
        }
        fs::write(module.join("module.contract"), declaration).unwrap();
        let compiled = super::compile_presented_app(app, None, false).unwrap();
        let mut config = super::MacosAppConfig::defaults_for("Meter");
        let selected = compiled.select(&mut config, true);
        assert!(selected.archive_plan.app_modules);
        let links = super::emit_links(&selected).1;
        assert_eq!(links.contains("func finishMacStreams() {}"), !streams);
        assert_eq!(links.contains("ExactMacClosingStreams"), streams);
    }
}

#[test]
fn seeded_output_alias_keeps_one_compiler_path() {
    let temp = tempfile::tempdir().unwrap();
    let real = temp.path().join("original");
    fs::create_dir(&real).unwrap();
    let alias = temp.path().join("alias");
    symlink(&real, &alias).unwrap();

    let first = compiler_work_dir(&real.join("out")).unwrap();
    let links = first.join("core-links.rs");
    fs::write(&links, "existing links").unwrap();
    let next = compiler_work_dir(&alias.join("out")).unwrap();
    assert_eq!(next, first, "Swift module paths must match byte for byte");
    assert_eq!(fs::read_to_string(links).unwrap(), "existing links");

    let other = compiler_work_dir(&alias.join("another")).unwrap();
    assert_ne!(other, first);
    assert!(compiler_work_dir(&first.join("core-links.rs")).is_err());
}

#[test]
#[cfg(target_os = "linux")]
fn seeded_non_utf8_work_path_reports_the_fix() {
    use std::{ffi::OsStr, os::unix::ffi::OsStrExt};
    let temp = tempfile::tempdir().unwrap();
    let hidden = temp.path().join(OsStr::from_bytes(b"out-\xff"));
    fs::create_dir(&hidden).unwrap();
    let alias = temp.path().join("alias");
    symlink(&hidden, &alias).unwrap();
    assert!(compiler_work_dir(&alias).unwrap_err().contains("UTF-8"));
}

#[test]
fn images_video_and_file_drags_select_the_app_file_reader() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let config = super::MacosAppConfig::defaults_for("Saved");
    for (element, expected) in [
        ("text \"Hi\"", 0),
        (r#"audio src="app:/data/chapter.wav" paused=true playbackRate=1.25"#, 1),
        ("link href=\"/\" draggable=true dataTransfer=DataTransfer(text=\"Hi\"):\n      text \"Hi\"", 0),
        ("link href=\"/\" draggable=true dataTransfer=DataTransfer(files=[\"app:/tmp/a\"], names=[\"A\"]):\n      text \"A\"", 1),
        ("image \"app:/data/photo.jpg\" alt=\"\" width=32 height=32", 1),
        ("video src=\"app:/data/clip.mp4\" width=32 height=32", 1),
    ] {
        let source = format!("component App:\n  view:\n    {element}\n");
        fs::write(dir.join("app.contract"), source).unwrap();
        let compiled = super::compile_presented_app(dir, None, false).unwrap();
        let mut selected = super::select_for_plan(&compiled.plan, &config, true);
        let audio = element.starts_with("audio");
        assert_eq!(selected.archive_plan.playback.audio, audio);
        assert!(!selected.archive_plan.playback.audio_reports);
        assert_eq!(
            super::frameworks(&selected).iter().any(|f| f == "AVFoundation"),
            audio || element.starts_with("video")
        );
        for pictures in [false, true] {
            selected.source_pictures = pictures;
            let readers = super::host_sources(&selected, dir, false)
                .iter()
                .filter(|p| p.ends_with("ExactAppFiles.swift"))
                .count();
            assert_eq!(readers, expected, "{element}, pictures={pictures}");
        }
    }
}

#[test]
fn video_controls_require_a_dedicated_development_host() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let config = super::MacosAppConfig::defaults_for("Clips");
    for (props, dedicated) in [
        ("", false),
        ("controls=false", false),
        ("controls=true", true),
        ("controls=shown", true),
    ] {
        fs::write(
            dir.join("app.contract"),
            format!(
                "component App:\n  state shown = false\n  view:\n    video src=\"https://media.example/clip.mp4\" {props} width=320 height=180\n"
            ),
        )
        .unwrap();
        let compiled = super::compile_presented_app(dir, None, false).unwrap();
        for release in [false, true] {
            let selected = super::select_for_plan(&compiled.plan, &config, release);
            let sources = super::host_sources(&selected, dir, false);
            let frameworks = super::frameworks(&selected);
            assert_eq!(
                sources
                    .iter()
                    .filter(|p| p.ends_with("VideoControls.swift"))
                    .count(),
                usize::from(dedicated),
                "{props}"
            );
            assert_eq!(
                frameworks.iter().filter(|f| *f == "AVKit").count(),
                usize::from(dedicated),
                "{props}"
            );
        }
        let (compatible, report) =
            super::compatibility::requirements(&compiled, &config, dir, false);
        assert_eq!(compatible, !dedicated, "{props}: {report}");
        let expected = if dedicated {
            serde_json::json!(["video_controls"])
        } else {
            serde_json::json!([])
        };
        assert_eq!(report["missing"], expected, "{props}: {report}");
    }
}

#[test]
fn seeded_workspace_and_popover_readers_match_the_release_archive() {
    let backdrop = include_str!("../../../apple/tool/tests/alerts/backdrop.contract");
    let modal = "component App:\n  view:\n    dialog popover=\"manual\" id=\"review\" aria-label=\"Review\":\n      text \"Review\"";
    let panel = include_str!("../tests/menus/sides.contract");
    let named = include_str!("../tests/menus/anchors.contract");
    let words = include_str!("../tests/words/app.contract");
    let config =
        super::MacosAppConfig::parse_json(include_str!("../tests/words/app.json"), "Words")
            .unwrap();
    let hello = super::MacosAppConfig::defaults_for("Hello");
    let no_action = words.replace(" dblclick=edit(w.id)", "");
    let reading = " -exact-type-select=w.reading";
    for (source, settings, activation, type_select) in [
        (
            include_str!("../../../apps/hello/app.contract"),
            &hello,
            false,
            false,
        ),
        (&no_action.replace(reading, ""), &config, false, false),
        (&words.replace(reading, ""), &config, true, false),
        (&no_action, &config, false, true),
        (words, &config, true, true),
        (backdrop, &hello, false, false),
        (modal, &hello, false, false),
        (panel, &hello, false, false),
        (named, &hello, false, false),
    ] {
        let plan = contract::compile(source).unwrap();
        let (selected, args) = super::preview_recipe_args(&plan, settings, true).unwrap();
        let tmp = tempfile::tempdir().unwrap();
        let work = tmp.path();
        let links = crate::links::emit_with_updates(&selected, true, false, true);
        super::write_host_headers(work, &selected, links, false).unwrap();
        let read = |file| fs::read_to_string(work.join(file)).unwrap();
        let workspace = settings.workspace.is_some();
        assert_eq!(work.join("Workspace.swift").exists(), workspace);
        if workspace {
            let table = read("Workspace.swift");
            assert_eq!(table.contains("func activateRow("), activation);
            assert_eq!(table.contains("typeSelectStringFor"), type_select);
            let links = read("Links.swift");
            assert!(links.contains(&format!("macTableActivation = {activation}")));
            assert!(links.contains(&format!("macTableTypeSelect = {type_select}")));
        }
        for (flag, enabled) in [
            ("exact_apple_backdrop", source == backdrop),
            ("exact_mac_type_select", type_select),
            ("exact_popover_side", source == panel || source == named),
        ] {
            assert_eq!(args.iter().any(|arg| arg.contains(flag)), enabled, "{flag}");
            let define = format!("#define {}", flag.to_ascii_uppercase());
            assert_eq!(read("Bridge.h").contains(&define), enabled, "{flag}");
        }
        for code in ["class MacDialogBackdrop", "func macDialogAppearance("] {
            assert_eq!(read("Links.swift").contains(code), source == backdrop);
        }
        let links = read("Links.swift");
        assert_eq!(
            args.iter().any(|a| a.contains("exact_popovers")),
            source == modal
        );
        for symbol in [
            "exact_snapshot_dialog_can_open",
            "exact_snapshot_set_modal_panel",
        ] {
            assert_eq!(links.contains(symbol), source == modal, "{symbol}");
        }
        assert_eq!(
            links.contains("func moveMacPopover("),
            source == modal || source == panel || source == named
        );
        let flag = args.iter().any(|arg| arg.contains("exact_popover_anchor"));
        let linked = links.contains("private func macNamedBox(");
        assert_eq!((flag, linked), (source == named, source == named));
        let scene = read("Scene.h");
        if let Some((before, guarded)) = scene.split_once("#ifdef EXACT_MAC_TYPE_SELECT") {
            assert!(!before.contains("type_select_offset"));
            let (extended, plain) = guarded.split_once("#else").unwrap();
            assert!(extended.contains("type_select_offset"));
            assert!(!plain.contains("type_select_offset"));
        } else {
            assert!(!type_select && !scene.contains("type_select_offset"));
        }
    }
}

#[test]
fn only_a_fixed_label_without_worlds_or_updates_uses_the_text_session() {
    let plan = contract::compile(include_str!("../../../apps/hello/app.contract")).unwrap();
    let config = super::MacosAppConfig::defaults_for("Hello");
    let hello = super::select_for_plan(&plan, &config, true);
    assert!(!hello.archive_plan.any_expression);
    for (worlds, updates) in [(false, false), (false, true), (true, false)] {
        let mut selected = hello.clone();
        super::finish_session(&mut selected, worlds, updates);
        let flags = selected.archive_plan.product_rustflags();
        assert_eq!(flags.contains(&"exact_apple_world"), worlds);
        assert_eq!(
            flags.contains(&"exact_text_root"),
            !worlds && !updates,
            "worlds={worlds}, updates={updates}"
        );
    }
}

#[test]
fn seeded_the_updates_setting_links_every_expression() {
    let plan = contract::compile(include_str!("../../../apps/hello/app.contract")).unwrap();
    for any in [false, true] {
        let mut config = super::MacosAppConfig::defaults_for("Hello");
        config.any_expression = any;
        let (selected, _) = super::preview_recipe_args(&plan, &config, true).unwrap();
        let mut archive = selected.archive_plan.clone();
        let links = archive
            .emit_links(&plan, true, None, &mut Default::default())
            .unwrap();
        assert_eq!(links.contains("lower: exact_core_eval::lower"), any);
        // An update that a build with the setting signs asks for it by name.
        assert_eq!(selected.capabilities().contains("core.any_expression"), any);
    }
}

#[test]
fn only_an_app_that_sets_font_smoothing_builds_its_reader() {
    let config = super::MacosAppConfig::defaults_for("Smooth");
    for (style, enabled) in [("", false), (" -webkit-font-smoothing=\"auto\"", true)] {
        let source = format!(
            "component App:\n  view:\n    column{style}:\n      input aria-label=\"Name\"\n"
        );
        let plan = contract::compile(&source).unwrap();
        let (selected, args) = super::preview_recipe_args(&plan, &config, true).unwrap();
        let (_, links) = crate::links::emit_with_updates(&selected, true, false, true);
        assert_eq!(links.contains("NSTextLayoutManagerDelegate"), enabled);
        assert_eq!(selected.scene_admission, enabled);
        let flag = args.iter().any(|arg| arg.contains("exact_font_smoothing"));
        assert_eq!(flag, enabled);
    }
}

#[test]
fn origin_build_reports_what_its_archive_cannot_carry() {
    let dir = tempfile::tempdir().unwrap();
    fs::write(
        dir.path().join("app.contract"),
        r#"type Clip = { id: string, sort: number }
collection clips: Clip key id origin:
  order (sort desc)

component App:
  state shown = false
  state draft = ""
  action send:
    draft = ""
  action receive(e: DragEvent):
    draft = e.files.map(f => f.name).join(",")
  view:
    column dropAccept="text/csv,.csv" drop=receive:
      audio "assets/song.mp3" controls=true
      video "assets/clip.mp4" controls=false
      video "assets/clip.mp4" controls=shown
      video "assets/clip.mp4" controls=true
      input bind=draft submit=send aria-label="Draft"
      input bind=draft aria-label="Preview"
      input bind=draft submit=send aria-label="Reply"
      list virtualized=true height=160 estimated-item-height=40:
        for c in clips:
          row height=40:
            text c.id
"#,
    )
    .unwrap();
    let Err(super::BuildError::Presentation(failure)) =
        super::compile_presented_app(dir.path(), None, false)
    else {
        panic!("the Origin build must refuse unsupported controls before packaging");
    };
    let sites = |key| {
        failure
            .refusals
            .iter()
            .find(|r| r.key.as_deref() == Some(key))
            .unwrap_or_else(|| panic!("missing {key} in {failure:?}"))
            .sites
            .len()
    };
    assert_eq!(sites("node.Audio"), 1);
    assert_eq!(sites("host.macos.video-controls"), 2);
    assert_eq!(sites("host.macos.field-submit"), 2);
    assert_eq!(sites("host.macos.file-drops"), 1);
}

fn image_events_release() -> (super::MacosAppConfig, super::SelectedPlan) {
    let config = super::MacosAppConfig::defaults_for("Images");
    let plan = contract::compile(
        r#"component App:
  state status = ""
  action loaded:
    status = "loaded"
  action failed(message: string):
    status = message
  view:
    column:
      image "assets/sample.png" alt="" load=loaded error=failed
      text status
"#,
    )
    .unwrap();
    let selected = super::select_for_plan(&plan, &config, true);
    (config, selected)
}

fn routed_release() -> (super::MacosAppConfig, super::SelectedPlan) {
    let config = super::MacosAppConfig::defaults_for("Home");
    let plan = contract::compile(include_str!("../tests/package/routed/app.contract")).unwrap();
    let selected = super::select_for_plan(&plan, &config, true);
    (config, selected)
}

#[cfg(target_os = "macos")]
#[test]
fn small_releases_typecheck_with_the_scene_header_they_select() {
    let config = super::MacosAppConfig::defaults_for("Log");
    let scroll = "    scroll height=100:\n      text \"Log\"\n";
    let grouped = "    list listStyle=\"inset-grouped\":\n      section:\n        row:\n          text \"Log\"\n";
    for (view, native) in [(scroll, false), (grouped, true)] {
        let plan = contract::compile(&format!("component App:\n  view:\n{view}")).unwrap();
        let selected = super::select_for_plan(&plan, &config, true);
        assert_eq!(selected.native_hints, native);
        typecheck_host(&config, selected);
    }
}

#[test]
fn releases_select_image_events_and_a_router_without_native_header() {
    let events = image_events_release().1.image_events;
    assert!(events.load && events.error);
    let routed = routed_release().1;
    assert!(routed.router && !routed.native_hints);
}

#[test]
fn a_contained_scroller_selects_the_native_header() {
    let config = super::MacosAppConfig::defaults_for("Log");
    for (policy, contained) in [("", false), ("overscroll-behavior-y=\"contain\"", true)] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    scroll height=100 {policy}:\n      text \"Log\"\n"
        ))
        .unwrap();
        let selected = super::select_for_plan(&plan, &config, true);
        assert_eq!(selected.native_hints, contained);
        let (_, links) = crate::links::emit_with_updates(&selected, true, false, true);
        assert_eq!(links.contains("extent?.overscroll_y"), contained);
    }
}

#[cfg(target_os = "macos")]
#[test]
fn smoothed_text_typechecks_without_a_field() {
    let config = super::MacosAppConfig::defaults_for("Smooth");
    let source =
        "component App:\n  view:\n    text \"Log\" -webkit-font-smoothing=\"antialiased\"\n";
    let plan = contract::compile(source).unwrap();
    let selected = super::select_for_plan(&plan, &config, true);
    assert!(selected.archive_plan.font_smoothing && !selected.field);
    typecheck_host(&config, selected);
}

#[test]
fn only_the_sized_control_samples_its_bezel() {
    let config = super::MacosAppConfig::defaults_for("Editor");
    for (view, sample) in [
        (r#"input aria-label="Title""#, ""),
        ("select aria-label=\"Status\":\n      option \"Open\"", ""),
        (
            r#"input aria-label="Title" -exact-control-size="small""#,
            "Field",
        ),
        (
            r#"select aria-label="Status" -exact-control-size="small":
      option "Open""#,
            "Select",
        ),
        (r#"button "Save" -exact-control-size="small""#, "Button"),
    ] {
        let plan = contract::compile(&format!("component App:\n  view:\n    {view}\n")).unwrap();
        let selected = super::select_for_plan(&plan, &config, true);
        let (_, links) = crate::links::emit_with_updates(&selected, true, false, true);
        assert_eq!(links.contains("macFieldFont("), sample == "Field", "{view}");
        assert_eq!(
            links.contains("popup.controlSize"),
            sample == "Select",
            "{view}"
        );
        assert!(!include_str!("../swift/FormControls.swift").contains("macFormSize("));
        for kind in ["Field", "Select", "Button"] {
            assert_eq!(
                links.contains(&format!("_ = mac{kind}Samples")),
                kind == sample,
                "{view}"
            );
        }
    }
}

#[test]
fn only_an_app_with_a_field_asks_appkit_for_its_border() {
    let mut config = super::MacosAppConfig::defaults_for("Notes");
    for (element, field) in [
        ("text \"Log\"", false),
        ("input value=\"\" aria-label=\"Title\"", true),
        ("textarea value=\"\" aria-label=\"Notes\"", true),
    ] {
        // Core runs on a worker only in an app with a virtual list.
        let source = format!(
            r#"component App:
  view:
    column:
      {element}
      list virtualized=true height=100:
        for i in range(8) key=`r${{i}}`:
          text `Row ${{i}}`
"#
        );
        let plan = contract::compile(&source).unwrap();
        for worker in [false, true] {
            config.worker_engine = worker;
            let selected = super::select_for_plan(&plan, &config, true);
            assert_eq!((selected.field, selected.worker_engine), (field, worker));
            let (_, links) = crate::links::emit_with_updates(&selected, true, false, true);
            let sampled = links.contains("  _ = macFieldBorder\n  return exact_");
            assert_eq!(sampled, field, "{element}");
            assert_eq!(links.contains("withFieldBorder"), field && worker);
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn buttons_in_the_designs_accent_typecheck_without_an_accent_color() {
    let dir = tempfile::tempdir().unwrap();
    let forma = "forma tint\n\ntheme\n  AccentColor = light-dark(#0b6b3a, #7fe0a8)\n";
    fs::write(dir.path().join("app.forma"), forma).unwrap();
    for style in ["filled", "prominent-glass"] {
        let source =
            format!("component App:\n  view:\n    button \"Go\" buttonStyle=\"{style}\"\n");
        fs::write(dir.path().join("app.contract"), source).unwrap();
        let app = super::compile_presented_app(dir.path(), None, false).unwrap();
        let mut config = super::MacosAppConfig::defaults_for("Tint");
        let selected = app.select(&mut config, true);
        assert!(selected.button_tint && !selected.scene_admission, "{style}");
        typecheck_host(&config, selected);
    }
}

#[cfg(target_os = "macos")]
#[test]
fn moving_dashes_typecheck_and_reach_the_view() {
    let config = super::MacosAppConfig::defaults_for("Strokes");
    let source = include_str!("../../../vector/tests/dashes/app.contract");
    let plan = contract::compile(source).unwrap();
    let selected = super::select_for_plan(&plan, &config, true);
    let (_, links) = super::emit_links(&selected);
    for call in ["vecView.setDashOffset(node, ", "vecView.setDashes(node, "] {
        assert!(links.contains(call), "{call}");
    }
    typecheck_host(&config, selected);
}

#[cfg(target_os = "macos")]
#[test]
fn image_events_links_typecheck_with_host_sources() {
    let (config, selected) = image_events_release();
    typecheck_host(&config, selected);
}

#[cfg(target_os = "macos")]
#[test]
fn router_without_native_header_typechecks_with_minimal_scene() {
    let (config, selected) = routed_release();
    typecheck_host(&config, selected);
}

#[cfg(target_os = "macos")]
#[test]
fn a_plain_route_sheet_typechecks_with_its_scene_header() {
    let config = super::MacosAppConfig::defaults_for("Picker");
    let source = r#"routes nav:
  edit "/" Editor:
    pick "/pick" modal Picker
component App:
  view:
    main navigationKey=`${top(nav).id}`:
      outlet
component Editor:
  state deck = "Inbox"
  action choose(value: string):
    deck = value
  action show:
    nav = push(nav, path("pick"), result=choose)
  view:
    button deck press=show
component Picker:
  action select:
    nav = back(nav, result="Travel")
  view:
    button "Travel" press=select
"#;
    let plan = contract::compile(source).unwrap();
    let selected = super::select_for_plan(&plan, &config, true);
    assert!(selected.route_sheets);
    typecheck_host(&config, selected);
}

#[cfg(target_os = "macos")]
#[test]
fn account_links_typecheck_with_host_sources() {
    let dir = super::root().join("apps/notes/release");
    let titled = tempfile::tempdir().unwrap();
    fs::copy(dir.join("app.json"), titled.path().join("app.json")).unwrap();
    let source = fs::read_to_string(dir.join("app.contract")).unwrap().replace(
        "    column gap=8:\n",
        "    column gap=8 navigationKey=`${top(nav).id}`:\n      header:\n        button \"Sign out\" press=signOut\n        input type=\"search\" value=draft input=typeDraft aria-label=\"Find\"\n      link href=\"/notes/42\" target=\"_blank\":\n        text \"Open note\"\n      text \"Yours\" user-select=\"text\"\n",
    );
    fs::write(titled.path().join("app.contract"), source).unwrap();
    for (dir, title_bar) in [(dir.as_path(), false), (titled.path(), true)] {
        let app = super::compile_presented_app(dir, None, false).unwrap();
        let mut config = super::MacosAppConfig::load(dir).unwrap();
        let selected = app.select(&mut config, true);
        assert!(selected.account.is_some());
        assert_eq!(
            (selected.nav_chrome, selected.header_search),
            (title_bar, title_bar)
        );
        typecheck_host(&config, selected);
    }
}

#[cfg(target_os = "macos")]
fn typecheck_host(config: &super::MacosAppConfig, selected: super::SelectedPlan) {
    typecheck_sources(config, selected, None);
}

#[cfg(target_os = "macos")]
pub(super) fn typecheck_sources(
    config: &super::MacosAppConfig,
    selected: super::SelectedPlan,
    packages: Option<super::local::Packages>,
) {
    let tmp = tempfile::tempdir().unwrap();
    let work = compiler_work_dir(tmp.path()).unwrap();
    super::write_host_headers(&work, &selected, super::emit_links(&selected), false).unwrap();
    let mut sources = super::host_sources(&selected, &work, false);
    if let Some(packages) = packages {
        let (sdk, triple, _) = super::compile_clock(&work, &config.minimum_os, false).unwrap();
        let ctx = super::local::Build {
            out: &work,
            cache: &work,
            resources: &work,
            sdk: &sdk,
            sdk_name: "macosx",
            triple: &triple,
            has_exact_modules: false,
        };
        packages
            .attach_swift(&ctx, &mut sources, None, false)
            .unwrap();
    }
    let mut compile = std::process::Command::new("xcrun");
    compile
        .args([
            "--sdk",
            "macosx",
            "swiftc",
            "-typecheck",
            "-whole-module-optimization",
            "-target",
        ])
        .arg(super::swift_target_triple(&config.minimum_os))
        .args(super::swift_imports(&work))
        .args(super::swift_defines(&selected))
        .args(sources);
    let output = compile.output().unwrap();
    assert!(
        output.status.success(),
        "{}",
        String::from_utf8_lossy(&output.stderr)
    );
}

#[test]
fn seeded_mac_swift_job_requires_all_cache_options() {
    let work = std::path::Path::new("/work/one");
    let flags = [
        "-explicit-module-build",
        "-cache-compile-job",
        "-cas-path",
        "-pch-output-dir",
    ];
    for release in [false, true] {
        let job = |help: &str| super::swift_job_flags(work, release, help);
        let args = job(&flags.join(" "));
        assert!(
            flags.iter().all(|f| args.iter().any(|a| a == f)),
            "{args:?}"
        );
        assert!(args.iter().any(|a| a == "-whole-module-optimization"));
        for flag in ["-Osize", "-g", "-emit-object"] {
            assert_eq!(args.iter().any(|a| a == flag), release);
        }
        assert_eq!(args.iter().any(|a| a == "DEVELOPMENT"), !release);
        for flag in flags {
            let partial = flags.join(" ").replace(flag, &format!("{flag}-other"));
            let uncached = job(&partial);
            assert_eq!(uncached, job(""));
            assert!(flags.iter().all(|f| !uncached.iter().any(|a| a == f)));
        }
    }
}

#[test]
#[cfg(target_os = "macos")]
#[ignore = "compiles a Mac host across staged paths and changed generated bindings"]
fn swift_reuses_unchanged_inputs_and_reads_changed_bindings() {
    use std::process::Command;
    let help = super::sdk_tool(
        "xcrun",
        &super::strings(&["--sdk", "macosx", "swiftc", "-help-hidden"]),
    )
    .unwrap();
    let tmp = tempfile::tempdir().unwrap();
    let work = compiler_work_dir(tmp.path()).unwrap();
    let flags = super::swift_job_flags(&work, false, &help);
    let traced = flags.iter().any(|arg| arg == "-cache-compile-job")
        && help
            .split_whitespace()
            .any(|arg| arg == "-Rcache-compile-job");
    fs::write(work.join("Bridge.h"), "#include \"Links.h\"\n").unwrap();
    fs::write(
        work.join("App.swift"),
        "import SwiftUI\n@main struct App { static func main() { print(bound() + label) } }",
    )
    .unwrap();
    for (stage, (bound, label, hit)) in [
        (10, 2, false),
        (10, 2, true),
        (11, 2, false),
        (11, 3, false),
        (11, 3, true),
    ]
    .into_iter()
    .enumerate()
    {
        fs::write(
            work.join("Links.h"),
            format!("static inline int bound(void) {{ return {bound}; }}\n"),
        )
        .unwrap();
        fs::write(
            work.join("Links.swift"),
            format!("let label: Int32 = {label}\n"),
        )
        .unwrap();
        let generation = tmp.path().join(stage.to_string());
        fs::create_dir(&generation).unwrap();
        // SwiftUI imports Symbols through SwiftUICore. The executable may share its name.
        let exe = generation.join("Symbols");
        let result = Command::new("xcrun")
            .current_dir(&work)
            .args([
                "--sdk",
                "macosx",
                "swiftc",
                "-parse-as-library",
                "-import-objc-header",
            ])
            .arg(work.join("Bridge.h"))
            .args(&flags)
            .args(traced.then_some("-Rcache-compile-job"))
            .arg("-module-cache-path")
            .arg(exact_apple_tool::swift_module_cache(&work))
            .args(["App.swift", "Links.swift", "-o"])
            .arg(&exe)
            .output()
            .unwrap();
        let diagnostic = String::from_utf8_lossy(&result.stderr);
        assert!(result.status.success(), "{diagnostic}");
        if traced {
            assert_eq!(
                diagnostic.contains("cache hit for input file"),
                hit,
                "{diagnostic}"
            );
        }
        let run = Command::new(exe).output().unwrap();
        assert!(run.status.success());
        assert_eq!(run.stdout, format!("{}\n", bound + label).as_bytes());
    }
}

#[test]
fn route_heights_select_the_first_detent_and_a_dedicated_host() {
    let source = include_str!("../tests/mail/route-heights.contract");
    let plain = source
        .replace(" width=640", "")
        .replace(" detents=\"fit-content large\"", "")
        .replace(" detents=\"50%,large\"", "");
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let config = super::MacosAppConfig::defaults_for("Sheet");
    let width_only = plain.replace("modal sizing", "modal width=640 sizing");
    for (text, sized, width) in [
        (source, true, true),
        (&plain, false, false),
        (&width_only, false, true),
    ] {
        fs::write(dir.join("app.contract"), text).unwrap();
        let app = super::compile_presented_app(dir, None, false).unwrap();
        for release in [true, false] {
            let selected = super::select_for_plan(&app.plan, &config, release);
            assert!(selected.route_sheets && !selected.dialogs);
            let (_, swift) = super::emit_links(&selected);
            assert_eq!(
                swift.contains(include_str!("../swift/RouteHeight.swift")),
                sized
            );
            assert_eq!(swift.contains("enum MacSheetHeight"), sized);
            assert_eq!(
                swift.contains(include_str!("../swift/FormWidth.swift")),
                width
            );
            assert_eq!(swift.contains("case 2: return 640.0"), width);
            if sized {
                assert!(swift.contains("case 2: return MacSheetHeight(\"fit-content\")"));
                assert!(!swift.contains("case 3: return MacSheetHeight("));
                assert!(swift.contains("case 4: return MacSheetHeight(\"50%\")"));
            }
        }
        let (_, report) = super::compatibility::requirements(&app, &config, dir, false);
        let missing = report["missing"].as_array().unwrap();
        assert_eq!(
            missing.iter().any(|key| key == "route_heights"),
            sized || width
        );
    }
}

#[test]
fn only_protocol_routes_link_window_delivery() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let module = root.join("modules/probe");
    fs::create_dir_all(module.join("macos")).unwrap();
    fs::write(module.join("macos/Probe.swift"), "").unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires auth.redirect\n  present read() -> string\n",
    )
    .unwrap();
    fs::write(
        root.join("app.contract"),
        r#"use read from "local/probe"
routes nav:
  home "/"
  order "/open" ?source: string identity window=reuse
component App:
  mutation answer as shape string
  action start:
    send answer = read()
  view:
    column:
      button "Read" press=start
      list virtualized=true listStyle="none" width=320 height=200 estimated-item-height=40:
        for i in range(80) key=`row${i}`:
          row height=40:
            text `Order ${i}`
"#,
    )
    .unwrap();
    let mut manifest = serde_json::json!({
        "app":{"id":"test.probe","name":"Probe"},
        "packages":["local/probe"], "grants":["auth.redirect"],
        "host":{"macos":{"urlSchemes":["appauth"]}},
    });
    for protocol in [None, Some("appauth"), Some("orders-demo")] {
        let routes = protocol == Some("orders-demo");
        if let Some(protocol) = protocol {
            manifest["protocol_handlers"] =
                serde_json::json!([{"protocol":protocol,"url":"/open?source=%s"}]);
        }
        fs::write(root.join("app.json"), manifest.to_string()).unwrap();
        let app = super::compile_presented_app(root, None, false).unwrap();
        for worker in [false, true] {
            let mut config = super::MacosAppConfig::load(root).unwrap();
            config.worker_engine = worker;
            let selected = app.select(&mut config, true);
            assert!(selected.multi_window && config.url_schemes.iter().any(|s| s == "appauth"));
            assert_eq!(selected.worker_engine, worker);
            let (header, swift) = super::emit_links(&selected);
            assert_eq!(header.contains("exact_app_protocol_window"), routes);
            assert_eq!(swift.contains("final class AppProtocolOpens"), routes);
            assert_eq!(swift.contains("protocolCandidates"), routes);
            assert_eq!(
                header.contains("exact_worker_take_protocol"),
                routes && worker
            );
        }
    }
}

#[test]
fn a_hidden_sheet_property_still_requires_a_dialog() {
    let dir = tempfile::tempdir().unwrap();
    fs::write(
        dir.path().join("app.contract"),
        r#"component App
  view
    column
      Panel(shown=false)
component Panel(shown: bool)
  view
    if shown:
      column navigationDetent="medium large":
        text "Options"
    else:
      text "Ready"
"#,
    )
    .unwrap();
    let error = super::compile_presented_app(dir.path(), None, false)
        .err()
        .expect("the sheet property needs a dialog");
    assert!(error.to_string().contains("navigationDetent"), "{error}");
}

#[test]
fn interestfor_checks_the_shared_tooltip_settings() {
    let parse = |settings| {
        super::MacosAppConfig::parse_json(&format!(r#"{{"web_tooltips":{settings}}}"#), "hint")
    };
    for invalid in [
        r#"{"hover_delay":100}"#,
        r#"{"hover_delay_ms":-1}"#,
        r#"{"focus_delay_ms":"120"}"#,
        r#"{"focus_delay_ms":65536}"#,
        "false",
    ] {
        let error = parse(invalid).unwrap_err();
        assert!(error.contains("web_tooltips"), "{error}");
    }
    let config =
        parse(r#"{"hover_delay_ms":0,"focus_delay_ms":65535,"placement":"below"}"#).unwrap();
    assert_eq!(config.tooltip_delays, [Some(0), Some(65535)]);
}

#[test]
fn only_an_app_with_a_labelled_text_links_its_reader() {
    let config = super::MacosAppConfig::defaults_for("Labels");
    for (view, expected) in [
        (r#"text "★ 4.9""#, false),
        (r#"button "Buy" aria-label="Buy now""#, false),
        (r#"text "★ 4.9" aria-label="4.9 of 5 stars""#, true),
    ] {
        let source = format!("component App:\n  view:\n    column:\n      {view}\n");
        let plan = contract::compile(&source).unwrap();
        let (_, swift) = super::emit_links(&super::select_for_plan(&plan, &config, true));
        assert_eq!(swift.contains("func macName("), expected, "{view}");
        assert_eq!(swift.contains("view.setAccessibilityLabel(name)"), expected);
    }
}

#[test]
fn interestfor_alone_selects_the_tooltip_timer_and_scene_field() {
    let config = super::MacosAppConfig::parse_json(
        r#"{"web_tooltips":{"hover_delay_ms":475,"focus_delay_ms":150}}"#,
        "hint",
    )
    .unwrap();
    for (attribute, expected) in [("aria-describedby", false), ("interestfor", true)] {
        let source = format!(
            r#"component App:
  view:
    column:
      button "Help" {attribute}="tip"
      text "More" id="tip" role="tooltip" popover="manual"
"#
        );
        let plan = contract::compile(&source).unwrap();
        let selected = super::select_for_plan(&plan, &config, true);
        let (_, swift) = super::emit_links(&selected);
        assert_eq!(selected.archive_plan.interest, expected);
        assert!(selected.archive_plan.text_popover);
        for token in [
            "NSInitialToolTipDelay",
            "macHoverDelay: Int? = 475",
            "macFocusDelay: Int? = 150",
        ] {
            assert_eq!(swift.contains(token), expected, "{attribute}: {token}");
        }
    }
}

#[test]
fn drops_and_file_inputs_link_picked_files_for_a_granted_reader() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path();
    let reader = app.join("modules/reader");
    fs::create_dir_all(reader.join("macos")).unwrap();
    fs::write(reader.join("macos/Reader.swift"), "import ExactAppModules").unwrap();
    fs::write(
        reader.join("module.contract"),
        r#"type Inspection = { size: int }

module:
  requires fs.read
  async inspect(path: string) -> Inspection
"#,
    )
    .unwrap();
    let source = r#"use inspect, Inspection from "local/reader"

component App:
  mutation result as shape Inspection
  action receive(EVENT):
    let path = match FILES.at(0) { case some(f) => f.path, case none => "" }
    if path != "":
      send result = inspect(path=path)
  view:
    VIEW
"#;
    let drop = "view dropAccept=\"x-exact/file\" drop=receive:\n      text \"Inspect\"";
    let input = "input type=\"file\" change=receive aria-label=\"Inspect\"";
    for (event, files, view, scope) in [
        ("event: DragEvent", "event.files", drop, "app:/data"),
        ("event: DragEvent", "event.files", drop, "app:/tmp"),
        ("files: Picked[]", "files", input, "app:/tmp"),
    ] {
        let source = source
            .replace("EVENT", event)
            .replace("FILES", files)
            .replace("VIEW", view);
        fs::write(app.join("app.contract"), source).unwrap();
        let manifest = serde_json::json!({
            "app": {"name":"Import", "id":"org.example.import"},
            "packages":["local/reader"], "grants":[format!("fs.read {scope}")]
        });
        fs::write(app.join("app.json"), manifest.to_string()).unwrap();
        let compiled = super::compile_presented_app(app, None, false);
        if scope == "app:/data" {
            let message = compiled.err().unwrap().to_string();
            assert!(message.contains("fs.read app:/tmp"), "{message}");
            continue;
        }
        let mut config = super::MacosAppConfig::load(app).unwrap();
        let selected = compiled.unwrap().select(&mut config, true);
        assert!(super::emit_links(&selected)
            .1
            .contains("services.registerPickedFiles"));
    }
}

#[cfg(target_os = "macos")]
#[test]
fn exact_build_compiles_in_the_folder_of_the_app_for_every_output() {
    use super::{build_artifacts, MacosBuildOptions, ReleaseOptions, DEFAULT_OUT};
    let app = tempfile::tempdir().unwrap();
    let out = tempfile::tempdir().unwrap();
    let write = |name: &str, text: &str| fs::write(app.path().join(name), text).unwrap();
    write("app.contract", "component App:\n  view:\n    text \"Hi\"\n");
    write("app.json", r#"{"app":{"id":"dev.example.hi","name":"Hi"}}"#);
    // The build refuses this file after it has chosen where to compile.
    write("delivery.json", "{}");
    let options = MacosBuildOptions {
        release: true,
        unsigned: true,
        out_dir: Some(out.path().into()),
        ..Default::default()
    };
    let caches = app.path().join(DEFAULT_OUT).join("work/.mac-build.lock");
    for shares_caches in [false, true] {
        let release = ReleaseOptions {
            shares_caches,
            ..Default::default()
        };
        assert!(build_artifacts(app.path(), &options, &release).is_err());
        assert_eq!(caches.exists(), shares_caches);
    }
    assert!(out.path().join("work/.mac-build.lock").exists());
}

#[test]
fn an_app_that_chooses_the_uniform_renderer_links_it_and_every_row_it_reads() {
    let text = "component App:\n  view:\n    column:\n      text \"Hello\"\n";
    let picture = format!("{text}      image \"https://example.com/a.png\" width=9 height=9\n");
    for (source, uniform) in [(text, false), (text, true), (&picture, true)] {
        let plan = contract::compile(source).unwrap();
        let mut config = super::MacosAppConfig::defaults_for("Drawn");
        config.uniform = uniform;
        let (selected, args) = super::preview_recipe_args(&plan, &config, true).unwrap();
        let (header, links) = crate::links::emit_with_updates(&selected, true, false, true);
        assert_eq!(header.contains("#include \"Uniform.h\""), uniform);
        let line = links.lines().find(|line| line.contains("macosIsUniform"));
        assert!(line.unwrap().ends_with(&uniform.to_string()), "{line:?}");
        assert_eq!(links.contains("UniformPages.of(host)?.show()"), uniform);
        let args = args.join(" ");
        for flag in [
            "uniform-text",
            "exact_tier2_text",
            "exact_typography",
            "exact_vectors",
        ] {
            assert_eq!(args.contains(flag), uniform, "{flag}: {args}");
        }
        // The host asks each text whether it has links or is in a dialog.
        let work = tempfile::tempdir().unwrap();
        super::write_host_headers(work.path(), &selected, (header, links), false).unwrap();
        let rows = fs::read_to_string(work.path().join("Scene.swift")).unwrap();
        assert_eq!(rows.contains("case `paragraphlinks`"), uniform);
        // Only an app that shows pictures has their rows, with either renderer.
        assert_eq!(args.contains("exact_canvas_images"), source == picture);
    }
}

#[test]
fn decorations_select_matching_scene_headers_and_archive_without_font_styles() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let plan = contract::compile(
        r#"decoration mention color="red"
component App:
  state note = "hi"
  action edit(value: string):
    note = value
  view:
    input aria-label="Note" value=note input=edit decorations=TextDecorations(value=note, spans=[])
"#,
    )
    .unwrap();
    let config = super::MacosAppConfig::defaults_for("Editor");
    for release in [true, false] {
        let mut selected = super::select_for_plan(&plan, &config, release);
        if !release {
            assert!(selected.widen(&config));
        }
        let args = super::core_archive_recipe(
            "out",
            &selected.archive_plan,
            release.then_some("links.rs"),
        )
        .unwrap()
        .join(" ");
        assert_eq!(args.contains("exact_core_dynamic"), !release);
        for flag in [
            "exact_typography",
            "exact_native",
            "exact_field_decorations",
        ] {
            assert!(args.contains(flag), "{flag}: {args}");
        }
        super::write_host_headers(app, &selected, super::emit_links(&selected), false).unwrap();
        let swift = fs::read_to_string(app.join("Scene.swift")).unwrap();
        let (_, expected) = exact_scene::OptionalHeaders::Native(
            false,
            false,
            true,
            args.contains("exact_scene_admission"),
            args.contains("exact_vectors"),
            args.contains("exact_canvas_images"),
            args.contains("exact_tier2_text"),
        )
        .headers();
        let version = |source: &str| {
            source
                .lines()
                .find_map(|line| line.strip_prefix("let sceneSchema: UInt32 = "))
                .unwrap()
                .parse::<u32>()
                .unwrap()
        };
        assert_eq!(version(&swift), version(&expected));
        assert!(swift.contains("ExactSceneFieldDecorations"));
    }
    crate::admit_plan(&plan, app, false).unwrap();
    fs::write(app.join("app.json"), r#"{"app":{"id":"dev.exact.editor","name":"Editor"},"worlds":{"world":"exact-game-vector-swarm"}}"#).unwrap();
    let errors = crate::admit_plan(&plan, app, false).unwrap_err();
    assert!(
        errors
            .iter()
            .any(|e| e.key.as_deref() == Some("prop.decorations")),
        "{errors:?}"
    );
}

#[test]
fn the_store_profile_refuses_a_process_grant() {
    let dir = tempfile::tempdir().unwrap();
    for grant in ["process.run git", "process.run"] {
        fs::write(
            dir.path().join("app.json"),
            format!(r#"{{"app":{{"id":"org.example.site","name":"Site"}},"grants":["{grant}"]}}"#),
        )
        .unwrap();
        let mut options = crate::MacosBuildOptions::default();
        super::configured(dir.path(), &options).unwrap();
        options.profile = Some(exact_toolchain_api::DistributionProfile::AppStore);
        let reason = super::configured(dir.path(), &options)
            .err()
            .unwrap()
            .to_string();
        assert!(
            reason.contains("process.run") && reason.contains("direct"),
            "{reason}"
        );
    }
}
