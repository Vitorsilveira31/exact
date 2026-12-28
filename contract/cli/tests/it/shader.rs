//! `@exact/shader`'s canvas before its WGSL is read (LLP 1181).
use std::path::PathBuf;

struct App(PathBuf);

impl App {
    fn new(name: &str) -> Self {
        let dir = std::env::temp_dir().join(format!("contract-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(
            dir.join("app.json"),
            r#"{"app":{"id":"example.fog","name":"Fog"},"packages":["@exact/shader"]}"#,
        )
        .unwrap();
        Self(dir)
    }

    fn compile(&self, view: &str) -> Result<exact_plan::Plan, Vec<contract::CompileError>> {
        let source = format!(
            "use shader as wgsl, ShaderState from \"@exact/shader\"\ncomponent App:\n  resource fx = exactSurface(\"fog\") as shape ShaderState\n  state rate = 1\n  view:\n    column:\n{view}\n      text fx.error\n"
        );
        let path = self.0.join("app.contract");
        std::fs::write(&path, source).unwrap();
        contract::compile_path_all(&path, false).map(|(plan, _)| plan)
    }
}

impl Drop for App {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn canvas(args: &str) -> String {
    format!("      canvas id=\"fog\" surface=wgsl(src=\"assets/fog.wgsl\"{args}) height=80")
}

#[test]
fn a_shader_canvas_is_named_by_its_id_and_drawn_on_the_web_and_android_only() {
    let app = App::new("shader-name");
    let plan = app
        .compile(&canvas(", renderScale=0.5, maxFps=30, playbackRate=rate"))
        .unwrap();
    assert_eq!(plan.str(plan.surfaces[0].name), "@exact/shader:fog");
    let file = app.0.join("app.plan");
    for target in ["web", "android"] {
        contract::check_plan_target(&plan, target, None, &file).unwrap();
        contract::preflight(&app.0, Some(target)).unwrap();
    }
    for target in ["ios", "macos", "linux", "windows", "tvos"] {
        let saved = contract::check_plan_target(&plan, target, None, &file).unwrap_err();
        assert!(saved[0].message.contains("`shader`"), "{saved:?}");
        let errors = contract::preflight(&app.0, Some(target)).unwrap_err();
        assert_eq!(errors.len(), 1, "{target}: {errors:?}");
        assert_eq!(errors[0].code, "contract-module-target-unsupported");
        assert!(
            errors[0].remedy.contains("`@exact/shader` (shader)"),
            "{errors:?}"
        );
    }
}

#[test]
fn each_shader_canvas_has_a_name_of_its_own() {
    let app = App::new("shader-names");
    let plain = canvas("").replace(" id=\"fog\"", "");
    let plan = app
        .compile(&[canvas(""), plain.clone(), plain].join("\n"))
        .unwrap();
    let names: Vec<_> = plan.surfaces.iter().map(|s| plan.str(s.name)).collect();
    let expected = ["fog", "shader", "shader 2"].map(|id| format!("@exact/shader:{id}"));
    assert_eq!(names, expected);
}

#[test]
fn a_shaders_own_arguments_are_checked_where_they_are_written() {
    const NO_COLOUR: &str = "surface \"@exact/shader:fog\" takes no color(…)";
    let app = App::new("shader-arguments");
    for (args, expected) in [
        (
            ", renderScale=0",
            "renderScale: expected a number above 0 and at most 1",
        ),
        (
            ", renderScale=1.5",
            "renderScale: expected a number above 0",
        ),
        (
            ", playbackRate=-1",
            "playbackRate: expected a number of at least 0",
        ),
        (", maxFps=29.97", "maxFps: expected a whole number"),
        (", alphaMode=\"soft\"", "alphaMode: expected \"opaque\""),
    ] {
        let errors = app.compile(&canvas(args)).unwrap_err();
        assert_eq!(errors.len(), 1, "{args}: {errors:?}");
        assert!(errors[0].message.contains(expected), "{errors:?}");
        // The argument's own column, on the canvas's line.
        assert_eq!(
            (errors[0].span.line, errors[0].span.col),
            (7, 59),
            "{errors:?}"
        );
    }
    for (view, expected) in [
        (
            "      canvas id=\"fog\" surface=wgsl() height=80".into(),
            "needs `src`",
        ),
        (
            canvas("").replace("src=\"assets/", "src=\"../"),
            "src: expected",
        ),
        (
            format!("{0}\n{0}", canvas("")),
            "more than one shader canvas",
        ),
        (canvas("").replace("wgsl(", "wgsl(1, "), "named arguments"),
        (canvas(", tint=color(\"red\")"), NO_COLOUR),
        (
            canvas("").replace("\"assets/fog.wgsl\"", "color(\"red\")"),
            NO_COLOUR,
        ),
    ] {
        let errors = app.compile(&view).unwrap_err();
        assert!(
            errors.iter().any(|e| e.message.contains(expected)),
            "{expected}: {errors:?}"
        );
    }
}
