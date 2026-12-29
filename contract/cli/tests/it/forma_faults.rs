//! A design file with a fault is named first, without a refusal at each use of its tokens.

/// Each refusal of an app with `design`, as `file:line id`.
fn refused(design: &str, value: &str) -> Vec<String> {
    let dir = std::env::temp_dir().join(format!("exact3-forma-faults-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    std::fs::write(dir.join("app.forma"), design).unwrap();
    let view = format!(
        r#"style Card:
  background-color="surface.page"
  padding="space.m"

component App:
  state count = 0
  action go:
    count = {value}
  action dense:
    setMode("density", "compact")
  view:
    column gap="space.m" border="1px solid surface.page" box-shadow="lift" class=Card:
      text "Hi" color=(count > 0 ? "surface.page" : "-exact-label")
      image "symbol:icon.logo" width=20 height=20 aria-label="Logo"
      button "Go" press=go
      button "Dense" press=dense bakcground-color="surface.page"
"#
    );
    std::fs::write(&path, view).unwrap();
    let Err(all) = contract::compile_path_all_warned(&path, false).0 else {
        panic!("the app has faults");
    };
    let line = |e: &contract::CompileError| {
        let file = e.file.as_deref().and_then(|f| f.file_name()).unwrap();
        format!("{}:{} {}", file.to_string_lossy(), e.span.line, e.id)
    };
    let lines = all.iter().map(line).collect();
    std::fs::remove_dir_all(&dir).unwrap();
    lines
}

const TOKENS: &str = "  surface.page = #ffffff
  space.m = 8px
  lift: box-shadow = 0 1px 2px #000000
";

#[test]
fn a_fault_in_the_design_is_named_first_and_alone() {
    let design = |axis: &str, line: &str| {
        format!("forma demo\n{axis}\ntheme\n{TOKENS}{line}\nicons\n  icon.logo = icon(sf \"star\", role \"pencil\")\n")
    };
    let axis = "\naxes\n  density = normal | compact\n";
    let typo = "app.contract:16 lower-unknown-attr";
    let types = "app.contract:8 type-assign";
    for (line, fault) in [
        ("  track.0 = #e06c48", "forma-syntax"),
        ("  ink = nosuch", "forma-unknown-token"),
    ] {
        let fault = format!("app.forma:10 {fault}");
        let broken = design(axis, line);
        assert_eq!(refused(&broken, "1"), [fault.as_str(), typo]);
        // A type error stops the build before it reads the design.
        assert_eq!(refused(&broken, "\"x\""), [fault.as_str(), types, typo]);
    }
    let sound = design(axis, "  track.a = #e06c48");
    assert_eq!(refused(&sound, "1"), [typo]);
}
