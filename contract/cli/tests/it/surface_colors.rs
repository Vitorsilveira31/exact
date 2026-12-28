//! `color(…)` as an argument of a surface (LLP 1009 D3).
use contract_lower::SurfaceType;
use exact_plan::{Plan, SurfacesId};
use std::path::PathBuf;

const DESIGN: &str = "forma t

theme
  surface.board = light-dark(#ffffff, #111111)
  board.dot = #336699
  space.gap = 8px
";

struct App(PathBuf);
impl App {
    fn new(design: &str, source: &str) -> Self {
        static NEXT: std::sync::atomic::AtomicU32 = std::sync::atomic::AtomicU32::new(0);
        let next = NEXT.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        let name = format!("exact-surface-colour-{}-{next}", std::process::id());
        let dir = std::env::temp_dir().join(name);
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("app.forma"), design).unwrap();
        std::fs::write(dir.join("app.contract"), source).unwrap();
        Self(dir)
    }
    /// A page with one canvas, `surface=board(<args>)`.
    fn board(args: &str) -> Self {
        Self::new(DESIGN, &format!("component App:\n  state on = true\n  view:\n    column:\n      canvas surface=board({args}) height=8\n"))
    }
    fn entry(&self) -> PathBuf {
        self.0.join("app.contract")
    }
    fn compile(&self) -> (Plan, contract::SourceMap) {
        contract::compile_path_mapped(&self.entry()).unwrap()
    }
    fn refusal(&self) -> String {
        contract::compile_path(&self.entry())
            .unwrap_err()
            .to_string()
    }
}

impl Drop for App {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

/// What the plan holds for each argument that is a colour.
fn colours(plan: &Plan) -> Vec<&str> {
    let args = plan.surfaces.iter().flat_map(|s| s.args.iter());
    args.filter_map(|arg| exact_core_plan::surface_colour(plan, arg))
        .collect()
}

#[test]
fn a_colour_is_a_token_a_role_or_a_css_colour_and_only_it_has_a_row() {
    let app = App::board(
        r#"a=color("surface.board"), on=on, b=color("-exact-label"), c=color("CANVAS"), d=color("rebeccapurple"), e=color("light-dark(white, rgb(0 0 0 / 50%))"), f="board.dot""#,
    );
    let (plan, map) = app.compile();
    assert_eq!(
        colours(&plan),
        [
            "surface.board",
            "-exact-label",
            "Canvas",
            "#663399ff",
            "light-dark(#ffffffff, #00000080)"
        ]
    );
    let types = map.surface_signature(SurfacesId(0)).unwrap();
    use SurfaceType::{Bool, Color, String};
    assert_eq!(types, [Color, Bool, Color, Color, Color, Color, String]);
    let plan = Plan::decode(&plan.encode()).unwrap();
    assert_eq!(colours(&plan).len(), 5);

    // The same canvas without the colours has no row for one.
    let (plain, _) = App::board("on=on, f=\"board.dot\"").compile();
    assert!(!plain.has_surface_colors());
}

#[test]
fn a_wrong_colour_is_refused_at_the_text() {
    for (args, id, message) in [
        (
            r#"a=color("surface.bord")"#,
            "forma-unknown-token",
            "Did you mean `surface.board`?",
        ),
        (
            r#"a=color("-exact-lable")"#,
            "forma-unknown-token",
            "Did you mean `-exact-label`?",
        ),
        (
            r#"a=color("space.gap")"#,
            "forma-unknown-token",
            "is no colour token",
        ),
        (
            r#"a=color("currentColor")"#,
            "forma-unknown-token",
            "no fixed CSS colour",
        ),
        (
            r#"a=color(on ? "board.dot" : "surface.board")"#,
            "type-surface-argument",
            "takes one literal",
        ),
        (r#"a=color()"#, "type-surface-argument", "takes one literal"),
        (
            r#"a=`${color("board.dot")}`"#,
            "type-unknown-function",
            "is an argument of a surface",
        ),
    ] {
        let why = App::board(args).refusal();
        assert!(why.contains(id) && why.contains(message), "{args}: {why}");
    }
    let state = "component App:\n  state dot = color(\"board.dot\")\n  view:\n    text dot\n";
    let why = App::new(DESIGN, state).refusal();
    assert!(why.contains("is an argument of a surface"), "{why}");
}

#[test]
fn a_token_outside_srgb_is_hex_unless_it_varies() {
    let design = "forma t

axes
  density = cozy | compact

dials
  hue: number = 295 in 0..360 step=1 runtime

theme
  wide = light-dark(#fafafa, oklch(0.3 0.04 250))
  modes = oklch(0.3 0.04 250)
    when density=compact: #112233
  dial = oklch(0.8 0.15 hue)
";
    let source = "component App:\n  view:\n    canvas surface=board(a=color(\"wide\"), b=color(\"modes\"), c=color(\"dial\")) height=8\n";
    let (plan, _) = App::new(design, source).compile();
    assert_eq!(
        colours(&plan),
        ["light-dark(#fafafaff, #1e2f41ff)", "modes", "dial"]
    );
}

#[test]
fn an_app_function_named_color_keeps_its_meaning() {
    let source = "fn color(n: string) -> number = n.length\ncomponent App:\n  view:\n    canvas surface=board(a=color(\"four\")) height=8\n";
    let (plan, map) = App::new(DESIGN, source).compile();
    assert!(!plan.has_surface_colors());
    let types = map.surface_signature(SurfacesId(0)).unwrap();
    assert_eq!(types, [SurfaceType::Number]);
}

#[test]
fn each_host_without_it_refuses_the_colour_by_its_name() {
    let app = App::board("a=color(\"oklch(0.3 0.04 250)\")");
    let (plan, map) = app.compile();
    for &target in contract::MODULE_TARGETS {
        let checks = [
            contract::check_plan_target(&plan, target, Some(&map), &app.entry()),
            contract::check_plan_target(&plan, target, None, &app.entry()),
        ];
        for checked in checks {
            if matches!(target, "web" | "android") {
                checked.unwrap();
                continue;
            }
            let why = format!("{:?}", checked.unwrap_err());
            assert!(why.contains("surface-color-target"), "{target}: {why}");
            let named = format!(
                "`a=color(…)` passes a colour to a surface, which {target} does not do yet"
            );
            assert!(why.contains(&named), "{why}");
        }
    }
}

#[test]
fn a_token_that_follows_a_mode_is_refused_on_every_host() {
    let design = "forma t

axes
  density = cozy | compact

theme
  board.dot = #336699
    when density=compact: #112233
";
    let source =
        "component App:\n  view:\n    canvas surface=board(a=color(\"board.dot\")) height=8\n";
    let app = App::new(design, source);
    let (plan, map) = app.compile();
    for target in ["web", "android"] {
        let checked = contract::check_plan_target(&plan, target, Some(&map), &app.entry());
        let why = format!("{:?}", checked.unwrap_err());
        assert!(why.contains("follows a mode or a dial"), "{why}");
    }
}

#[test]
fn a_refusal_names_the_file_of_the_canvas() {
    let source = "use Board from \"./board.contract\"\ncomponent App:\n  view:\n    Board()\n";
    let app = App::new(DESIGN, source);
    let board =
        "component Board:\n  view:\n    canvas surface=board(a=color(\"board.dot\")) height=8\n";
    std::fs::write(app.0.join("board.contract"), board).unwrap();
    let (plan, map) = app.compile();
    let errors = contract::check_plan_target(&plan, "ios", Some(&map), &app.entry()).unwrap_err();
    let error = errors
        .iter()
        .find(|e| e.message.contains("`a=color(…)`"))
        .unwrap();
    let file = error.file.as_ref().and_then(|file| file.file_name());
    assert_eq!(file.unwrap(), "board.contract");
    assert_eq!(error.span.line, 3);
}

#[test]
fn a_role_that_the_design_gives_a_wide_colour_has_it_in_srgb() {
    let given = "light-dark(#0055cc, oklch(0.7 0.15 250))";
    let design = format!(
        "forma t\n\ntheme\n  AccentColor = {given}\n  Canvas = {given}\n  board = AccentColor\n"
    );
    let source = "component App:\n  view:\n    canvas surface=board(a=color(\"AccentColor\"), b=color(\"Canvas\"), c=color(\"board\"), d=color(\"LinkText\")) height=8\n";
    let (plan, map) = App::new(&design, source).compile();
    let srgb = "light-dark(#0055ccff, #4ba3f7ff)";
    let accent = format!("AccentColor={srgb}");
    assert_eq!(colours(&plan), [&*accent, srgb, srgb, "LinkText"]);
    let entry = std::path::Path::new("app.contract");
    contract::check_plan_target(&plan, "android", Some(&map), entry).unwrap();
}
