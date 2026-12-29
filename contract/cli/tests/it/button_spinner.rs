//! A `progress` in a native button: the system's spinner in the place of the symbol.
use crate::button_role::each_target;

fn app(face: &str) -> String {
    format!(
        "component App:\n  state saving = true\n  state step = \"Saving\"\n  action save:\n    saving = !saving\n    step = step + \".\"\n  view:\n    column:\n      button buttonStyle=\"bordered-prominent\" press=save disabled=saving testId=\"save\":\n{face}"
    )
}

const SAVE: &str = r#"        if saving:
          progress aria-label="Saving"
        else:
          image "symbol:checkmark"
        text "Save"
"#;

fn spinners(plan: &exact_plan::Plan) -> Vec<String> {
    let strings = plan.strings.iter();
    let reserved = strings.filter(|s| s.starts_with(exact_kernel_style::BUTTON_SPINNER));
    reserved.map(str::to_owned).collect()
}

#[test]
fn a_native_button_shows_a_spinner_in_the_place_of_its_symbol() {
    let source = "symbol:sf/-exact-progress";
    let computed = SAVE.replace("\"Saving\"", "step");
    let unnamed = SAVE.replace(" aria-label=\"Saving\"", "");
    for (face, words) in [
        (SAVE, "|Saving"),
        (&*computed, "|"),
        (&*unnamed, ""),
        (
            "        progress aria-label=\"Saving\"\n        text \"Save\"\n",
            "|Saving",
        ),
    ] {
        for (host, plan) in each_target("spinner", &app(face)) {
            if !matches!(host, "ios" | "macos" | "web" | "test") {
                let refusal = plan.unwrap_err();
                assert!(
                    refusal.contains("Put it beside the button"),
                    "{host}: {refusal}"
                );
                continue;
            }
            let plan = plan.unwrap_or_else(|e| panic!("{host}: {e}"));
            // A browser shows the element in its own button.
            let spinner = (host != "web").then(|| format!("{source}{words}"));
            assert_eq!(spinners(&plan), Vec::from_iter(spinner), "{host}: {face}");
            assert_eq!(
                exact_core_plan::button_spinner(&plan),
                host != "web",
                "{host}"
            );
        }
    }
    let plain = app("        text \"Save\"\n");
    for (host, plan) in each_target("no-spinner", &plain) {
        assert!(!exact_core_plan::button_spinner(&plan.unwrap()), "{host}");
    }
}

/// A button without a `buttonStyle` keeps the look it had.
#[test]
fn a_progress_does_not_give_a_custom_button_the_native_look() {
    let source = app(SAVE).replace(" buttonStyle=\"bordered-prominent\"", "");
    for (host, plan) in each_target("custom-spinner", &source) {
        let plan = plan.unwrap_or_else(|e| panic!("{host}: {e}"));
        assert!(!exact_core_plan::button_spinner(&plan), "{host}");
        assert!(plan.strings.iter().any(|s| s == "progress"), "{host}");
    }
}

/// UIKit and AppKit draw the buttons of a bar without a `buttonStyle`.
#[test]
fn a_bar_button_shows_a_spinner_on_apple_hosts() {
    let source = r#"component App:
  state saving = true
  action save:
    saving = !saving
  view:
    main:
      header:
        h1 "Notes"
        button press=save testId="save":
          if saving:
            progress aria-label="Saving"
          text "Save"
"#;
    let bottom = source.replace(
        "      header:\n        h1 \"Notes\"\n",
        "      row role=\"toolbar\" toolbarPlacement=\"bottom\" aria-label=\"Tools\":\n",
    );
    let window = bottom
        .replace("component App:", "type Page = { platform: string }\ncomponent App:\n  resource page = exactPage() as shape Page")
        .replace(r#"toolbarPlacement="bottom""#, r#"toolbarPlacement=(page.platform == "macos" ? "window" : "") id="notes""#)
        .replace("button press", r#"button id="save" press"#);
    for (source, hosts) in [
        (source, &["ios", "macos"][..]),
        (&bottom, &["ios"]),
        (&window, &["macos"]),
    ] {
        for (host, plan) in each_target("bar-spinner", source) {
            let plan = plan.unwrap_or_else(|e| panic!("{host}: {e}"));
            let shown = exact_core_plan::button_spinner(&plan);
            assert_eq!(shown, hosts.contains(&host), "{host}: {source}");
        }
    }
}

#[test]
fn a_native_button_refuses_what_is_no_spinner() {
    for (face, reason) in [
        (
            "        progress value=0.5\n        text \"Save\"\n",
            "no `value`",
        ),
        (
            "        progress width=30\n        text \"Save\"\n",
            "no `width`",
        ),
        (
            "        progress\n        progress\n        text \"Save\"\n",
            "one `image`",
        ),
        (
            "        progress\n        image \"symbol:checkmark\"\n        text \"Save\"\n",
            "one `image`",
        ),
        ("        progress aria-label=\"Saving\"\n", "`aria-label`"),
        (
            "        row:\n          progress\n        text \"Save\"\n",
            "not a `row`",
        ),
    ] {
        for (host, plan) in each_target("bad-spinner", &app(face)) {
            let error = plan.err().unwrap_or_else(|| panic!("{host} takes {face}"));
            assert!(error.contains(reason), "{host}: {reason}: {error}");
        }
    }
}
