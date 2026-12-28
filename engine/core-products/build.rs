use exact_core_link::{
    emit, emit_appkit, emit_appkit_development, emit_uikit, emit_uikit_development,
};
use std::{
    env, fs,
    path::{Path, PathBuf},
};

#[path = "tests/support/android_cases.rs"]
mod android_cases;
#[path = "tests/support/border_cases.rs"]
mod border_cases;
#[path = "tests/support/height_cases.rs"]
mod height_cases;
#[path = "tests/support/indexed_plans.rs"]
mod indexed_plans;
#[path = "tests/support/selection_cases.rs"]
mod selection_cases;

fn main() {
    let output = PathBuf::from(env::var_os("OUT_DIR").expect("Cargo output directory"));
    let source = r##"component App:
  view:
    column flex=1:
      list listStyle="inset-grouped" height=220 testId="form":
        section:
          row testId="item":
            text "Name"
        section background-color="transparent":
          row testId="bare":
            text "Profile"
      list listStyle="inset-grouped" height=220 background-color="light-dark(#f2f2f7, #000000)" testId="custom":
        section:
          row:
            text "Setting"
      view background-color="light-dark(#ffffff, #1c1c1e)" border-radius=26 width=80 height=40 testId="authored"
"##;
    let form = contract::compile(source).unwrap();
    let theme = r##"theme:
  grouped-background = "#abcdee"
  secondary-grouped-background = "#c8102e"

"##;
    let themed = contract::compile(&format!("{theme}{source}")).unwrap();
    fs::write(output.join("apple-themed.plan"), themed.encode()).unwrap();
    fs::write(output.join("apple-form.plan"), form.encode()).unwrap();
    let mac = |plan| emit_appkit(plan, false, false, false, false);
    for (name, links) in [
        ("themed", mac(&themed)),
        ("mac", mac(&form)),
        (
            "mac-development",
            emit_appkit_development(&form, true, false, false, false),
        ),
        ("ios", emit_uikit(&form, false, false, false, false)),
    ] {
        fs::write(output.join(format!("apple-form-{name}.rs")), links.unwrap()).unwrap();
    }

    indexed_plans::write(&output);
    clip_choice(&output);
    any_expression(&output);

    let engine = "../core-engine/tests/fixtures";
    let link = "../core-link/tests/fixtures";
    let plan = "../core-plan/tests/fixtures";
    let sources = [
        ("hello", "../../apps/hello", "app"),
        ("opacity-only", engine, "opacity-only"),
        ("line-clamp", link, "line-clamp"),
        ("colour", link, "colour"),
        ("box-math", "fixtures", "box-math"),
        ("row-math", "fixtures", "row-math"),
        ("live-font", "fixtures", "live-font"),
        ("grouped-button", "fixtures", "grouped-button"),
        ("list", "fixtures", "list-product"),
        ("optional-footer", "fixtures", "optional-footer"),
        ("display-fill", plan, "display-length-fill"),
        ("display-nested", plan, "display-length-nested"),
        ("route", "fixtures", "route-product"),
        ("extreme-math", "fixtures", "extreme-math"),
        ("theme-or-live", "fixtures", "theme-or-live"),
        ("live-lengths", "fixtures", "live-lengths"),
        ("invalid-height", "fixtures", "invalid-height"),
        ("compact-top", "fixtures", "compact-top"),
    ];
    let fixtures = sources.into_iter().map(|(name, dir, stem)| {
        let path = format!("{dir}/{stem}.contract");
        println!("cargo:rerun-if-changed={path}");
        let source = fs::read_to_string(path).unwrap();
        let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{name}: {e}"));
        (name, plan)
    });
    let write = |name: &str, variant: &str, plan: exact_plan::Plan, native: bool| {
        let links = match (name, native) {
            ("box-math" | "row-math", _) => exact_core_link::emit_android(&plan),
            ("compact-top", _) => emit_appkit(&plan, false, false, true, false),
            ("live-font", _) => emit_uikit_development(&plan, false, false, true, false),
            (_, true) => emit_uikit(&plan, false, false, true, false),
            _ => emit(&plan),
        }
        .unwrap_or_else(|e| panic!("{name}: {e}"));
        fs::write(output.join(format!("{name}.{variant}.rs")), links).unwrap();
        if variant != "without" {
            fs::write(output.join(format!("{name}.plan")), plan.encode()).unwrap();
        }
    };
    for (name, plan) in fixtures.chain(selection_cases::length_aliases(&output)) {
        let all_native = matches!(name, "optional-footer" | "invalid-height");
        let native = all_native
            || matches!(
                name,
                "line-clamp" | "grouped-button" | "direct" | "alias" | "override"
            );
        if all_native {
            let mac = emit_appkit(&plan, false, false, true, false).unwrap();
            fs::write(output.join(format!("{name}.mac.rs")), mac).unwrap();
            let android = exact_core_link::emit_android(&plan).unwrap();
            fs::write(output.join(format!("{name}.android.rs")), android).unwrap();
        }
        if name == "grouped-button" {
            let mac = emit_appkit(&plan, false, false, true, false).unwrap();
            fs::write(output.join("grouped-button.mac.rs"), mac).unwrap();
            let mac = emit_appkit_development(&plan, false, false, true, false).unwrap();
            fs::write(output.join("grouped-button.mac-development.rs"), mac).unwrap();
            let ios = emit_uikit_development(&plan, false, false, true, false).unwrap();
            fs::write(output.join("grouped-button.ios-development.rs"), ios).unwrap();
        }
        write(name, "links", plan, native);
    }
    for name in ["number-tokens", "modes"] {
        let app = Path::new("fixtures").join(name);
        println!("cargo:rerun-if-changed={}", app.display());
        let plan = contract::compile_path(&app.join("app.contract")).unwrap();
        let android = exact_core_link::emit_android(&plan).unwrap();
        fs::write(output.join(format!("{name}.android.rs")), android).unwrap();
        write(name, "links", plan, true);
    }
    println!("cargo:rerun-if-changed=fixtures/dials");
    let dials = contract::compile_path("fixtures/dials/app.contract".as_ref()).unwrap();
    write("dials", "links", dials, false);
    for (name, plan) in android_cases::products() {
        let links = exact_core_link::emit_android(&plan).unwrap_or_else(|e| panic!("{name}: {e}"));
        fs::write(output.join(format!("{name}.links.rs")), links).unwrap();
    }
    for (name, plan) in border_cases::products() {
        let links = exact_core_link::emit_android(&plan).unwrap_or_else(|e| panic!("{name}: {e}"));
        fs::write(output.join(format!("{name}.links.rs")), links).unwrap();
    }
    for (cases, native) in [
        (selection_cases::CASES, false),
        (height_cases::HEIGHTS, false),
        (selection_cases::UIKIT, true),
    ] {
        for &(name, source, fragment, replacement) in cases {
            let without = source.replace(fragment, replacement);
            for (variant, source) in [("with", source), ("without", without.as_str())] {
                let plan = selection_cases::compile(&output, name, variant, source);
                if name == "mounted-leading" && variant == "with" {
                    write(name, "uikit", plan.clone(), true);
                }
                write(name, variant, plan, native);
            }
        }
    }
}

/// An app that toggles its clips and hidden texts, and the two apps that write each state.
fn clip_choice(output: &Path) {
    let path = "fixtures/clip-choice.contract";
    println!("cargo:rerun-if-changed={path}");
    let source = fs::read_to_string(path).unwrap();
    let plan = contract::compile(&source).unwrap();
    fs::write(output.join("clip-choice.plan"), plan.encode()).unwrap();
    for (name, links) in [
        ("generic", emit(&plan)),
        ("android", exact_core_link::emit_android(&plan)),
        ("ios", emit_uikit(&plan, false, false, true, false)),
        ("mac", emit_appkit(&plan, false, false, true, false)),
    ] {
        let links = links.unwrap_or_else(|e| panic!("{name}: {e}"));
        fs::write(output.join(format!("clip-choice.{name}.rs")), links).unwrap();
    }
    for (state, arm) in [("on", 0), ("off", 1)] {
        let fixed = source.lines().map(|line| {
            let Some((before, choice)) = line.rsplit_once(" ? ") else {
                return format!("{line}\n");
            };
            let (arms, after) = choice.split_once(')').unwrap();
            let (before, _) = before.rsplit_once("=(").unwrap();
            let word = arms.split(" : ").nth(arm).unwrap();
            format!("{before}={word}{after}\n")
        });
        let plan = contract::compile(&fixed.collect::<String>()).unwrap();
        fs::write(
            output.join(format!("clip-choice.{state}.plan")),
            plan.encode(),
        )
        .unwrap();
    }
}

/// Releases that link any expression, beside those of the same apps that do not, and updates
/// with expressions that the apps lack.
fn any_expression(output: &Path) {
    use exact_core_link::{emit_apple_with_sites, Reach};
    let path = "fixtures/any-expression.contract";
    println!("cargo:rerun-if-changed={path}");
    let update = contract::compile(&fs::read_to_string(path).unwrap()).unwrap();
    fs::write(output.join("any-expression.plan"), update.encode()).unwrap();
    let text = "component App:\n  state count = 1\n  view:\n    text (count > 0 && count < 3 ? \"Today\" : \"Away\")\n";
    let text = contract::compile(text).unwrap();
    fs::write(output.join("any-text.plan"), text.encode()).unwrap();
    // Updates with kinds that the app lacks, beside one that brings none.
    let views = [
        ("none", "text \"New\" testId=\"new\""),
        ("field", "input aria-label=\"Name\""),
        ("date", "input type=\"date\" aria-label=\"Day\""),
        (
            "switch",
            "input type=\"checkbox\" role=\"switch\" aria-label=\"On\"",
        ),
        ("run", "text:\n        text \"a\"\n        text \"b\""),
        (
            "padding",
            "text:\n        text \"a\"\n        text \"b\" padding-left=4",
        ),
        (
            "border",
            "text:\n        text \"a\"\n        text \"b\" border-left-width=1",
        ),
    ];
    let lone = "component App:\n  view:\n    text \"Hello\"\n";
    let app = r#"component App:
  state count = 1
  action more:
    count = 2
  view:
    column:
      button "More" aria-label="More" press=more
      text (count == 1 ? "Today" : "Away")
"#;
    let every: String = views.map(|(_, view)| format!("      {view}\n")).concat();
    for (name, view) in views {
        let update = contract::compile(&format!("{app}      {view}\n")).unwrap();
        fs::write(
            output.join(format!("any-{name}.kind.plan")),
            update.encode(),
        )
        .unwrap();
    }
    let every = format!("{app}{every}");
    fs::write(
        output.join("any-every.kind.plan"),
        contract::compile(&every).unwrap().encode(),
    )
    .unwrap();
    // A release that shares the census keys of controls and paragraphs with looks that it lacks.
    let plain = format!(
        r#"{app}      header:
        text "Title" letter-spacing=1 white-space="pre-wrap"
      input type="text" aria-label="Name"
      input type="checkbox" role="checkbox" aria-label="On"
      input type="range" min=0 max=10 step=1 aria-label="Level"
      text "-" aria-hidden=true
      box width=4 height=4 background-color="green" border-width=1
      text:
        text "a"
        text "b" padding-left=4
"#
    );
    for (kind, source) in [
        ("expression", app),
        ("text", lone),
        ("every", &every),
        ("plain", &plain),
    ] {
        let app = contract::compile(source).unwrap();
        for (name, reach) in [("own", Reach::Plan), ("any", Reach::Expressions)] {
            let mut gaps = Default::default();
            let host = exact_core_plan::AdmissionHost::UIKit;
            let (links, _) =
                emit_apple_with_sites(&app, false, false, host, None, reach, &mut gaps).unwrap();
            fs::write(output.join(format!("any-{kind}.{name}.rs")), links).unwrap();
        }
    }
}
