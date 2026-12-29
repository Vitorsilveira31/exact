use super::{android::run_app, finding, finding_sites, run};

#[test]
fn every_window_host_draws_a_loop_in_a_drawing_or_in_its_group() {
    let chart = r##"component App:
  state paths = ["M0 0L10 10"]
  view:
    svg width=20 height=20 viewBox="0 0 20 20":
      for d in paths key=d:
        path d=d stroke="#127654" fill="none"
"##;
    let grouped = chart
        .replace("      for", "      g opacity=0.5:\n        for")
        .replace("        path", "          path");
    let app = br#"{"app":{"id":"org.example.chart","name":"Chart"}}"#;
    for host in ["ios", "macos", "android", "linux", "windows"] {
        for source in [chart, &grouped] {
            let files = &[("app.contract", source.as_bytes()), ("app.json", app)];
            let (out, _) = run(&format!("exact check {host} --json"), files);
            assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        }
    }
}

fn android_vectors(source: &str, accepted: bool) -> [exact_op::Envelope; 2] {
    let manifest = br#"{"app":{"name":"Chart","id":"org.example.chart"},"host":{"android":{}}}"#;
    let files = [("app.contract", source.as_bytes()), ("app.json", manifest)];
    let (check, scratch) = run("exact check android", &files);
    let (build, _) = run("exact build android --profile app-drop --plan", &files);
    let path = scratch.0.join("app.contract");
    let contract::PortCompiled::Ordinary(plan, map) = contract::CompileSession::new()
        .compile_path_ported_for_target(&path, "android")
        .unwrap()
    else {
        panic!("expected a drawing without a collection")
    };
    let baked = exact_vector::bake_android(&plan);
    assert_eq!(baked.is_ok(), accepted, "{:?}", baked.as_ref().err());
    assert_eq!(
        check.exit_code,
        i32::from(!accepted),
        "{:?}",
        check.findings
    );
    assert_eq!(build.exit_code, check.exit_code);
    assert_eq!(build.findings, check.findings);
    let (_, refused) =
        exact_vector::lower::lower_catalogue(&plan, None, exact_vector::Catalogue::Android);
    let findings = check
        .findings
        .iter()
        .filter(|f| f.actual.as_deref() == Some("host.android.vector"))
        .collect::<Vec<_>>();
    assert_eq!(findings.len(), refused.len());
    let reasons = refused
        .iter()
        .map(|r| format!("svg plan node {}: {}; {}", r.site, r.what, r.fix))
        .collect::<Vec<_>>();
    assert_eq!(baked.err().unwrap_or_default(), reasons.join("\n"));
    for (finding, issue) in findings.into_iter().zip(refused) {
        let site = issue.site as usize;
        assert!(finding.message.contains(&issue.what), "{finding:?}");
        assert_eq!(finding.expected.as_ref(), Some(&issue.fix));
        let span = if let Some(id) = issue.binding {
            let binding = plan.binding(id);
            map.binding_source(site, binding.kind, binding.id)
                .unwrap()
                .1
        } else {
            let (_, (start, _)) = map.node(site).unwrap();
            start
        };
        let (start, end) = contract::edits::span_byte_range(source, span).unwrap();
        let range = finding.range.as_ref().unwrap();
        assert_eq!(
            (&*range.file, range.start, range.end),
            ("app.contract", start, end)
        );
    }
    [check, build]
}

#[test]
fn android_checks_the_vector_corpus_with_the_packager() {
    android_vectors(
        include_str!("../../../vector/tests/corpus/app.contract"),
        true,
    );
    android_vectors(
        include_str!("../../../vector/tests/arguments/app.contract"),
        true,
    );
}

#[test]
fn android_locates_every_catalogue_refusal_even_when_engine_admission_fails() {
    // The compiler refuses the filter element for native hosts before the catalogue is asked.
    let drawing = include_str!("../../../vector/tests/refused/app.contract")
        .replace("        filter id=\"f\"\n", "");
    android_vectors(&drawing, false);
}

#[test]
fn android_draws_shapes_that_follow_data() {
    let app = |shape: &str| {
        format!(
            r##"component App:
  state n = 3
  state label = "Food"
  action flip:
    n = n + 1
  view:
    column padding=48:
      svg width=100 height=100 viewBox="0 0 100 100" stroke="#ff5a47" aria-label=label:
        {shape}
      button "Flip" press=flip
"##
        )
    };
    for shape in [
        "path d=`M0 ${n * 9}L50 20L100 ${n * 5}`",
        "polyline points=`0,${n} 50,20`",
        "line x1=0 y1=n x2=9 y2=9",
        "circle cx=n cy=15 r=n stroke-width=n fill=(n > 5 ? \"red\" : \"blue\")",
        "rect x=2 y=2 width=n height=9 stroke-opacity=(n * 0.1)",
        "path d=\"M0 0L9 9\" stroke-dasharray=\"4 2\" stroke-dashoffset=n",
        "circle r=n pathLength=100 stroke-dasharray=`${n} 100`",
        "circle r=9 stroke-dasharray=\"9\" stroke-dashoffset=n transition=\"stroke-dashoffset 1s\"",
    ] {
        android_vectors(&app(shape), true);
    }
    let key = "host.android.vector";
    for (shape, what, fix) in [
        (
            "circle r=9 pathLength=n stroke-dasharray=\"4 2\"",
            "a dynamic pathLength",
            "literal number above 0",
        ),
        (
            "circle r=n transition=\"r 1s\"",
            "transition of r on <circle>",
            "target iOS",
        ),
        (
            "circle r=n transition=\"r 1s\"",
            "transition of r",
            "target iOS",
        ),
    ] {
        let source = app(shape);
        for out in android_vectors(&source, false) {
            assert_eq!(finding_sites(&out, key), [("app.contract", 9)], "{shape}");
            let issue = finding(&out, key).unwrap();
            assert!(issue.message.contains(what), "{}", issue.message);
            assert!(issue.expected.as_deref().unwrap().contains(fix), "{shape}");
        }
    }
}

#[test]
fn a_view_box_from_state_names_the_way_out() {
    let source = "component App:
  state x = 0
  action go:
    x = x + 1
  view:
    column:
      button \"Go\" press=go
      svg width=20 height=20 viewBox=`${x} 0 20 20`:
        path d=\"M0 0L9 9\" stroke=\"red\"
";
    for host in ["android", "ios", "macos"] {
        let out = run_app(&format!("exact check {host}"), source);
        assert_eq!(out.exit_code, 1, "{host}");
        let said = format!("{:?}", out.findings);
        assert!(said.contains("compute the points in its units"), "{said}");
    }
    assert_eq!(run_app("exact check web", source).exit_code, 0);
}

#[test]
fn svg_paint_accepts_a_system_role_token_on_apple_hosts() {
    let source = br#"component App:
  view:
    column background-color="surface.card":
      svg width=20 height=20 viewBox="0 0 20 20":
        rect width=20 height=20 fill="surface.card"
"#;
    let check = |host: &str, value: &str| {
        let theme = format!("forma sample\n\ntheme\n  surface.card = {value}\n");
        run(
            &format!("exact check {host} --json"),
            &[("app.contract", source), ("app.forma", theme.as_bytes())],
        )
        .0
    };
    let role = "-exact-secondary-grouped-background";
    let pair = "light-dark(#FFFFFF, #1C1C1E)";
    for (host, value) in [("ios", role), ("macos", role), ("android", pair)] {
        let report = check(host, value);
        assert_eq!(report.exit_code, 0, "{host}: {:?}", report.findings);
    }
    // The engine gives the shape the accent, so only the token itself has a finding.
    let tint = check("ios", "AccentColor");
    assert!(finding(&tint, "theme.contextual").is_some());
    assert!(finding(&tint, "host.ios.vector").is_none());

    let report = check("android", role);
    assert_eq!(report.exit_code, 1);
    assert!(finding(&report, "theme.contextual").is_none());
    let key = "host.android.vector";
    assert_eq!(finding_sites(&report, key), [("app.contract", 5)]);
    let issue = serde_json::to_value(finding(&report, key).unwrap()).unwrap();
    let message = issue["message"].as_str().unwrap();
    let fix = issue["expected"].as_str().unwrap();
    for detail in [
        "Android",
        "theme token",
        "surface.card",
        "SVG paint",
        "system role",
        role,
    ] {
        assert!(message.contains(detail), "{message}");
    }
    assert!(
        fix.contains("surface.card") && fix.contains(pair) && !fix.contains("or a theme token"),
        "{fix}"
    );
    let text = exact_cli::render::envelope(&report);
    for line in [message, fix] {
        assert_eq!(text.matches(line).count(), 1, "{text}");
    }
}

#[test]
fn native_forma_fields_use_both_oklch_schemes() {
    let source = br#"component App:
  view:
    input aria-label="Label" background-color="surface.field" color="ink.field" border-radius=8 padding=8
"#;
    let theme = br#"forma palette

theme
  surface.field = light-dark(oklch(90% 0.01 70), oklch(25% 0.04 80 / 80%))
  ink.field = light-dark(#121212, oklch(98% 0.01 60))
"#;
    let files = &[
        ("app.contract", source.as_slice()),
        ("app.forma", theme.as_slice()),
        (
            "app.json",
            br#"{"app":{"id":"org.example.palette","name":"Palette"}}"#.as_slice(),
        ),
    ];
    for host in ["ios", "macos", "android", "linux", "windows", "web"] {
        let (report, _) = run(&format!("exact check {host}"), files);
        assert_eq!(report.exit_code, 0, "{host}: {:?}", report.findings);
    }
}

#[test]
fn a_ring_that_follows_state_passes_on_every_native_host() {
    let source = r##"component App:
  state percent = 25
  view:
    svg width=120 height=120 viewBox="0 0 120 120" aria-label=`${percent} percent`:
      circle cx=60 cy=60 r=54 fill="none" stroke="#1f6feb" stroke-width=8
        pathLength=100 stroke-dasharray=`${percent} 100`
        transform="rotate(-90 60 60)"
"##;
    let app = br#"{"app":{"id":"org.example.ring","name":"Ring"}}"#;
    let files = &[("app.contract", source.as_bytes()), ("app.json", app)];
    for host in ["ios", "macos", "android", "linux", "windows"] {
        let (report, _) = run(&format!("exact check {host}"), files);
        assert_eq!(report.exit_code, 0, "{host}: {:?}", report.findings);
    }
    // A desktop would show the change at once.
    let moving = source.replace("svg ", "svg transition=\"r 1s\" ");
    let files = &[("app.contract", moving.as_bytes()), ("app.json", app)];
    for host in ["linux", "windows"] {
        let (report, _) = run(&format!("exact check {host}"), files);
        assert_eq!(report.exit_code, 1, "{host}: {:?}", report.findings);
    }
}

#[test]
fn strict_preview_names_each_filter_primitive_at_its_uses() {
    let source = br#"component App:
  view:
    svg width=10 height=10:
      filter id="f":
        feFlood flood-color="red" result="a"
        feBlend in="a" in2="SourceGraphic"
        feFlood flood-color="blue"
"#;
    let (out, _) = run("exact check --strict", &[("app.contract", source)]);
    for tag in ["feFlood", "feBlend"] {
        let issue = finding(&out, &format!("node.{tag}")).unwrap_or_else(|| panic!("{out:?}"));
        assert!(issue.message.contains(tag));
    }
    assert_eq!(
        finding_sites(&out, "node.feFlood"),
        [("app.contract", 5), ("app.contract", 7)]
    );
    assert_eq!(finding_sites(&out, "node.feBlend"), [("app.contract", 6)]);
    assert!(finding(&out, "node.SvgFe").is_none());
}

#[test]
fn a_refused_svg_transition_is_named_once_with_its_element() {
    let source = br#"component App:
  state n = 0
  view:
    column:
      svg width=9 height=9:
        circle r=(n) transition="r 200ms"
        circle r=4 transition="all 200ms"
      view opacity=(n) transition="opacity 200ms steps(3)"
      view opacity=(n) transition="r 200ms, opacity 200ms"
      svg opacity=(n) fill=(n == 0 ? "red" : "blue") transition="opacity 200ms, fill 200ms":
        linearGradient id="g":
          stop stop-color="red" transition="fill 200ms"
        circle r=4
"#;
    let (r, all) = ((6, Some("r on <circle")), (7, Some("all on <circle")));
    // A box has a refusal of its own, which does not repeat the drawing's.
    for (host, expected) in [
        (
            "ios",
            vec![all, (8, None), (9, None), (12, Some("fill on <stop"))],
        ),
        (
            "macos",
            vec![r, all, (8, None), (9, None), (10, Some("fill on <svg"))],
        ),
    ] {
        let (check, _) = run(
            &format!("exact check {host}"),
            &[("app.contract", source.as_slice())],
        );
        let mut said = Vec::new();
        for f in check
            .findings
            .iter()
            .filter(|f| f.message.contains("transition"))
        {
            let named = f.message.split_once("a transition of ");
            let named = named.and_then(|(_, rest)| Some(rest.split_once('>')?.0));
            let lines = f.range.iter().chain(f.related.iter().map(|r| &r.range));
            let own = f.actual.as_deref() == Some("value.style.transition");
            assert_eq!(own, named.is_none(), "{f:?}");
            said.extend(lines.map(|r| (r.line, named)));
        }
        said.sort_unstable();
        assert_eq!(said, expected, "{:?}", check.findings);
    }
}

/// The refusal names the author's value, points at the shapes and gives a drawing that passes.
#[test]
fn a_changing_child_of_an_svg_is_refused_with_a_drawing_that_the_host_accepts() {
    let app = |shapes: &str| {
        format!("fn dots(points: number[]) -> string = points.map(x => `M${{x}} 50h4`).join(\"\")\n\ncomponent App:\n  state points = [4, 40]\n  state show = true\n  derive whole = show && points.length > 1\n  view:\n    column:\n{shapes}")
    };
    let svg = |shapes: &str| {
        app(&format!(
            "      svg viewBox=\"0 0 24 24\" width=24 height=24:\n{shapes}"
        ))
    };
    let twice = svg("        if whole:\n          circle cx=5 cy=5 r=4\n        if show:\n          circle cx=15 cy=5 r=4\n");
    let grouped =
        svg("        g opacity=0.5:\n          if whole:\n            circle cx=5 cy=5 r=4\n");
    let each = svg("        for x in points key=x:\n          circle cx=x cy=5 r=4\n");
    let chosen = svg(
        "        for x in points key=x:\n          if x > 5:\n            circle cx=x cy=5 r=4\n",
    );
    let painted = svg("        circle cx=5 cy=5 r=4 fill=(whole ? \"red\" : \"none\")\n        if show:\n          circle cx=15 cy=5 r=4\n");
    let sized = svg("        g opacity=0.5:\n          circle cx=5 cy=5 r=(whole ? 10 : 0)\n");
    let sized_items =
        svg("        for x in points key=x:\n          circle cx=x cy=5 r=(x > 5 ? 10 : 0)\n");
    let joined = svg("        path d=dots(points) stroke=\"red\"\n");
    let around = app("      for x in points key=x:\n        svg viewBox=\"0 0 24 24\" width=24 height=24:\n          circle cx=5 cy=5 r=4\n");
    for host in ["ios", "macos", "android", "linux", "windows"] {
        let check = |source: &str| {
            let manifest = br#"{"app":{"id":"org.example.drawing","name":"Drawing"}}"#;
            let files = [
                ("app.contract", source.as_bytes()),
                ("app.json", manifest.as_slice()),
            ];
            let (out, _) = run(&format!("exact check {host}"), &files);
            (out.exit_code, exact_cli::render::envelope(&out))
        };
        let refused = |source: &str, words: &[&str], lines: &[u32]| {
            let (code, text) = check(source);
            assert_eq!(code, 1, "{host}: {text}");
            assert!(words.iter().all(|w| text.contains(w)), "{host}: {text}");
            assert!(!text.contains("Load"), "{host}: {text}");
            // Linux reports no place in the source.
            let placed = |line| text.contains(&format!("app.contract:{line}:"));
            assert!(
                host == "linux" || lines.iter().all(placed),
                "{host}: {text}"
            );
        };
        let hide = "hide it with a value: fill=(on ? colour : \"none\")";
        let named = ["an `if` on `whole` inside an SVG", hide];
        refused(&twice, &named, &[11, 13]);
        if matches!(host, "ios" | "macos") {
            for nested in [&grouped, &chosen] {
                let (code, text) = check(nested);
                assert_eq!(code, 0, "{host}: {text}");
            }
        } else {
            refused(&grouped, &named, &[12]);
            refused(&chosen, &["an `if` inside an SVG", hide], &[12]);
        }
        let repairs = [&painted, &around, &sized, &joined, &each, &sized_items];
        for repair in repairs {
            let (code, text) = check(repair);
            assert_eq!(code, 0, "{host}: {text}");
        }
    }
}
