//! @ref LLP 1121 D9 (stage 8 C2) — `forma-unreachable`: for each target the
//! app ships, each control parameter it sets that the target's host does
//! not honour there (the schema's control-role table), once a target,
//! control and parameter, in one line for each override; `best-effort` says
//! nothing; a node's own row wins over the role.

use std::path::PathBuf;

fn app(name: &str, targets: &str, design: &str, view: &str) -> PathBuf {
    let dir = std::env::temp_dir().join(format!("exact3-controls-{name}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("app.json"), format!("{{\"app\": {{\"id\": \"dev.test.controls\", \"name\": \"Controls\"}}, \"host\": {{{targets}}}}}")).unwrap();
    std::fs::write(
        dir.join("app.forma"),
        format!("forma t\n\ntheme\n  // One colour in both schemes.\n{design}"),
    )
    .unwrap();
    std::fs::write(dir.join("app.contract"), view).unwrap();
    dir.join("app.contract")
}

/// The `forma-unreachable` messages, sorted.
fn unreachable(path: &std::path::Path) -> Vec<String> {
    let (plan, warnings) = contract::compile_path_all_warned(path, false);
    plan.unwrap_or_else(|e| panic!("{e:?}"));
    let mut out: Vec<String> = warnings
        .iter()
        .filter(|w| w.id == "forma-unreachable")
        .map(|w| w.message.clone())
        .collect();
    out.sort();
    out
}

const SWITCHES: &str = "component App\n  state on = true\n  action check(checked: bool)\n    on = checked\n  view\n    column accent-color=\"accent.brand\"\n      input type=\"checkbox\" switch checked=on change=check aria-label=\"A\"\n      input type=\"checkbox\" switch checked=on change=check aria-label=\"B\"\n";

#[test]
fn an_accent_on_switches_is_unreachable_on_the_mac_only() {
    let path = app(
        "switch",
        "\"macos\": {}, \"web\": {}",
        "  accent.brand = #e0218a\n",
        SWITCHES,
    );
    let said = unreachable(&path);
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(
        said[0].starts_with("accent-color on macOS switches: NSSwitch draws the system accent"),
        "{said:?}"
    );
    // What ships the Mac, which `exact new` writes unasked, and how to stop.
    assert!(
        said[0].ends_with(
            "The app ships macos (app.json `host.macos`); not shipping it? delete those keys"
        ),
        "{said:?}"
    );
    // A control and its disabled state that the Mac leaves alike: one line.
    let both = SWITCHES.replace("aria-label=\"B\"", "aria-label=\"B\" disabled=true");
    let path = app(
        "switch-disabled",
        "\"macos\": {}",
        "  accent.brand = #e0218a\n",
        &both,
    );
    let said = unreachable(&path);
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(
        said[0].starts_with("accent-color on macOS switches and disabled switches: NSSwitch"),
        "{said:?}"
    );
    // Shipping the web alone: nothing.
    let path = app(
        "switch-web",
        "\"web\": {}",
        "  accent.brand = #e0218a\n",
        SWITCHES,
    );
    assert_eq!(unreachable(&path), Vec::<String>::new());
}

#[test]
fn best_effort_is_silent_and_an_unset_parameter_is_not_judged() {
    // The Mac's checkbox is exact and its disabled prominent button best-effort
    // (measured in a key window): no word for either.
    let view = "component App\n  state on = true\n  action check(checked: bool)\n    on = checked\n  action go\n    on = on\n  view\n    column\n      input type=\"checkbox\" checked=on change=check aria-label=\"A\" accent-color=\"accent.brand\"\n      button \"Go\" buttonStyle=\"bordered-prominent\" press=go disabled=true accent-color=\"accent.brand\"\n";
    let path = app(
        "checkbox",
        "\"macos\": {}",
        "  accent.brand = #e0218a\n",
        view,
    );
    assert_eq!(unreachable(&path), Vec::<String>::new());
    // A disabled checkbox under an accent is none on the Mac (AppKit draws it grey): said.
    let disabled = view.replace(
        "change=check aria-label",
        "change=check disabled=true aria-label",
    );
    let path = app(
        "checkbox-disabled",
        "\"macos\": {}",
        "  accent.brand = #e0218a\n",
        &disabled,
    );
    let said = unreachable(&path);
    assert!(
        said.iter().any(|s| s.contains("disabled checkbox")),
        "{said:?}"
    );
    // A switch with no accent anywhere: nothing set, nothing unreachable.
    let plain = SWITCHES.replace(" accent-color=\"accent.brand\"", "");
    let path = app(
        "plain",
        "\"macos\": {}",
        "  accent.brand = #e0218a\n",
        &plain,
    );
    assert_eq!(unreachable(&path), Vec::<String>::new());
}

#[test]
fn a_field_role_is_judged_unless_the_field_writes_its_own_row() {
    let design = "  Field = #fff1a8\n";
    let view = "component App\n  state words = \"a\"\n  action write(value: string)\n    words = value\n  view\n    input value=words change=write aria-label=\"Words\"\n";
    let path = app("field", "\"macos\": {}", design, view);
    let said = unreachable(&path);
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(
        said[0].starts_with(
            "Field on macOS fields: AppKit's bezeled NSTextField draws its own ground"
        ),
        "{said:?}"
    );
    let own = view.replace(
        "aria-label=\"Words\"",
        "aria-label=\"Words\" background-color=\"#ffffff\"",
    );
    let path = app("field-own", "\"macos\": {}", design, &own);
    assert_eq!(unreachable(&path), Vec::<String>::new());

    // With no class the field uses the design's background again.
    let conditional = format!(
        "{}\nstyle Painted\n  background-color=\"#ffffff\"\n",
        view.replace(
            "input value",
            "input class=(words == \"a\" ? Painted : none) value"
        )
    );
    let path = app("field-class", "\"macos\": {}", design, &conditional);
    assert_eq!(unreachable(&path), said);
}

#[test]
fn a_disabled_prominent_button_on_ios_says_the_platform_draws_it() {
    let view = "component App\n  state busy = true\n  action go\n    busy = !busy\n  view\n    button \"Post\" buttonStyle=\"prominent-glass\" press=go disabled=busy\n";
    let path = app("glass", "\"ios\": {}", "  AccentColor = #e0218a\n", view);
    let said = unreachable(&path);
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(said[0].starts_with("accent-color on iOS disabled prominent buttons: iOS draws a disabled prominent glass button grey"), "{said:?}");
}

/// The design's `AccentColor` reaches every control, so the line says when to leave it and how to
/// colour only what names a token. A token on a control has no such choice.
#[test]
fn an_accent_role_says_what_to_use_instead() {
    let instead = "name the token otherwise, as in `brand.accent`";
    let view = SWITCHES.replace(" accent-color=\"accent.brand\"", "");
    let design = "  AccentColor = #0b66d6\n";
    let said = unreachable(&app("role", "\"macos\": {}", design, &view));
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(said[0].contains(instead), "{said:?}");
    let design = "  accent.brand = #0b66d6\n";
    let said = unreachable(&app("row", "\"macos\": {}", design, SWITCHES));
    assert!(!said[0].contains(instead), "{said:?}");
}

/// a class may set the button's style; a conditional class's accent counts; a type in
/// capitals is the same control; a control of the author's own (`appearance="none"`) is not
/// judged.
#[test]
fn classes_conditions_and_appearance_none() {
    let design = "  accent.brand = #e0218a\n";
    let view = "style Primary\n  buttonStyle=\"bordered-prominent\"\n\nstyle Brand\n  accent-color=\"accent.brand\"\n\nstyle Plain\n  opacity=1\n\ncomponent App\n  state on = true\n  state busy = true\n  action check(checked: bool)\n    on = checked\n  action go\n    busy = !busy\n  view\n    column class=(on ? Brand : Plain)\n      input type=\"CHECKBOX\" switch checked=on change=check aria-label=\"A\"\n      button \"Post\" class=Primary press=go disabled=busy\n      input type=\"checkbox\" switch appearance=\"none\" checked=on change=check aria-label=\"B\"\n";
    let path = app("classes", "\"macos\": {}, \"ios\": {}", design, view);
    let said = unreachable(&path);
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(said[0].contains("macOS switches (NSSwitch"), "{said:?}");
    assert!(
        said[0].contains("iOS disabled prominent buttons (iOS draws"),
        "{said:?}"
    );
    // The `appearance="none"` switch alone: nothing.
    let own = view
        .replace(
            "      input type=\"CHECKBOX\" switch checked=on change=check aria-label=\"A\"\n",
            "",
        )
        .replace(
            "      button \"Post\" class=Primary press=go disabled=busy\n",
            "",
        );
    let path = app("own", "\"macos\": {}", design, &own);
    assert_eq!(unreachable(&path), Vec::<String>::new());
}

/// One declaration that several hosts' controls leave alone is one line: it names the hosts,
/// each part's controls and why, the hosts that agree once, and how to stop shipping each.
#[test]
fn one_declaration_is_one_line_naming_its_hosts() {
    let view = "component App\n  state on = true\n  state size = \"m\"\n  action check(checked: bool)\n    on = checked\n  action pick(value: string)\n    size = value\n  action go\n    on = on\n  view\n    column accent-color=\"accent.brand\"\n      input type=\"checkbox\" switch checked=on change=check aria-label=\"A\"\n      select value=size change=pick aria-label=\"Size\"\n        option \"Medium\" value=\"m\"\n      button \"Post\" buttonStyle=\"prominent-glass\" press=go disabled=true\n";
    let path = app(
        "collapse",
        "\"web\": {}, \"ios\": {}, \"macos\": {}, \"linux\": {}, \"windows\": {}",
        "  accent.brand = #e0218a\n",
        view,
    );
    let said = unreachable(&path);
    assert_eq!(said.len(), 1, "{said:?}");
    let line = &said[0];
    assert!(
        line.starts_with(
            "accent-color on iOS, macOS, the web, Linux and Windows: the platform's look stands on "
        ),
        "{line}"
    );
    for part in [
        "macOS switches (NSSwitch draws the system accent)",
        "macOS selects (NSPopUpButton takes no tint)",
        "the web's selects (a browser's select takes no accent-color)",
        "Linux and Windows selects (the neutral look, as the web's, draws a closed select without the accent)",
        "iOS disabled prominent buttons (iOS draws a disabled prominent glass button grey",
        "the web's disabled prominent buttons (a browser draws every button style as its plain button; use a background-color instead of a buttonStyle)",
        "Linux and Windows disabled prominent buttons (the neutral look draws",
    ] {
        assert!(line.contains(part), "{part} in {line}");
    }
    assert!(line.contains("(the first at line 12)"), "{line}");
    assert!(
        line.ends_with("; not shipping one? removing `linux` from `app.json` removes linux; otherwise delete its keys"),
        "{line}"
    );
}

/// `accent-color="auto"` is the platform's accent, no override; the node's own `buttonStyle`
/// and `appearance` hold over its class's; a timed `progress start=…` is a bar; a field's
/// text colour every class it may take gives exempts it, one a branch may clear does not.
#[test]
fn auto_precedence_timed_progress_and_sure_rows() {
    let design = "  accent.brand = #e0218a\n  Field = #fff1a8\n";
    let auto = "component App\n  state on = true\n  action check(checked: bool)\n    on = checked\n  view\n    column accent-color=\"accent.brand\"\n      input type=\"checkbox\" switch accent-color=\"auto\" checked=on change=check aria-label=\"A\"\n";
    assert_eq!(
        unreachable(&app("auto", "\"macos\": {}", design, auto)),
        Vec::<String>::new()
    );
    let own = "style Own\n  appearance=\"none\"\n\nstyle Loud\n  buttonStyle=\"prominent-glass\"\n\ncomponent App\n  state on = true\n  state busy = true\n  action check(checked: bool)\n    on = checked\n  action go\n    busy = !busy\n  view\n    column accent-color=\"accent.brand\"\n      input type=\"checkbox\" switch class=Own appearance=\"auto\" checked=on change=check aria-label=\"A\"\n      button \"Post\" class=Loud buttonStyle=\"plain\" press=go disabled=busy\n";
    let said = unreachable(&app(
        "precedence",
        "\"macos\": {}, \"ios\": {}",
        design,
        own,
    ));
    assert!(
        said.iter()
            .any(|m| m.starts_with("accent-color on macOS switches")),
        "{said:?}"
    );
    assert!(
        !said.iter().any(|m| m.contains("prominent buttons")),
        "{said:?}"
    );
    let timed =
        "component App\n  view\n    progress start=0 end=1000 accent-color=\"accent.brand\"\n";
    // A timed progress: the web's bar (exact), the Mac's spinner (none;
    // iOS's is best-effort since the spinner rule, so says nothing).
    assert!(unreachable(&app("timed-web", "\"web\": {}", design, timed)).is_empty());
    assert!(unreachable(&app("timed", "\"macos\": {}", design, timed))
        .iter()
        .any(|m| m.contains("macOS spinners")));

    let both = "style Red\n  background-color=\"#ff0000\"\n\nstyle Blue\n  background-color=\"#0000ff\"\n\ncomponent App\n  state flag = true\n  state words = \"a\"\n  action write(value: string)\n    words = value\n  view\n    input class=(flag ? Red : Blue) value=words change=write aria-label=\"W\"\n";
    assert!(unreachable(&app("both", "\"macos\": {}", design, both)).is_empty());
    let cleared = "component App\n  state flag = true\n  state words = \"a\"\n  action write(value: string)\n    words = value\n  view\n    input background-color=(flag ? \"#ff0000\" : none) value=words change=write aria-label=\"W\"\n";
    assert_eq!(
        unreachable(&app("cleared", "\"macos\": {}", design, cleared)).len(),
        1
    );
}

/// each branch of a conditional class holds on its own; a node's own row that may clear wins
/// over its class's; a switch that is native in one branch is judged.
#[test]
fn branches_hold_apart() {
    let design = "  accent.brand = #e0218a\n  Field = #fff1a8\n";
    let head = "style Primary\n  buttonStyle=\"filled\"\n\nstyle Plain\n  buttonStyle=\"plain\"\n\nstyle Red\n  background-color=\"#ff0000\"\n\ncomponent App\n  state flag = true\n  state on = true\n  state words = \"a\"\n  action check(checked: bool)\n    on = checked\n  action write(value: string)\n    words = value\n  action go\n    flag = !flag\n  view\n    column accent-color=\"accent.brand\"\n";
    let button = format!(
        "{head}      button \"Post\" class=(flag ? Primary : Plain) press=go disabled=flag\n"
    );
    assert!(
        unreachable(&app("branch-button", "\"ios\": {}", design, &button))
            .iter()
            .any(|m| m.contains("disabled prominent buttons"))
    );
    let field = format!("{head}      input class=Red background-color=(flag ? \"#ff0000\" : none) value=words change=write aria-label=\"W\"\n");
    assert!(
        unreachable(&app("branch-field", "\"macos\": {}", design, &field))
            .iter()
            .any(|m| m.starts_with("Field on"))
    );
    let switch = format!("{head}      input type=\"checkbox\" switch appearance=(flag ? \"auto\" : \"none\") checked=on change=check aria-label=\"S\"\n");
    assert!(
        unreachable(&app("branch-switch", "\"macos\": {}", design, &switch))
            .iter()
            .any(|m| m.contains("macOS switches"))
    );
}

/// `role="switch"` is a switch (a conditional `type` chooses only between text fields, which
/// compile refuses otherwise); an accent that is `auto` in one branch and authored in the
/// other is set.
#[test]
fn role_switch_conditional_type_and_accent() {
    let design = "  accent.brand = #e0218a\n";
    let base = "component App\n  state flag = true\n  state on = true\n  state level = 5\n  action check(checked: bool)\n    on = checked\n  action slide(value: number)\n    level = value\n  view\n    column accent-color=\"accent.brand\"\n";
    let role = format!("{base}      input type=\"checkbox\" role=\"switch\" checked=on change=check aria-label=\"S\"\n");
    assert!(unreachable(&app("role", "\"macos\": {}", design, &role))
        .iter()
        .any(|m| m.contains("macOS switches")));
    let mixed = "component App\n  state flag = true\n  state on = true\n  action check(checked: bool)\n    on = checked\n  view\n    input type=\"checkbox\" switch accent-color=(flag ? \"auto\" : \"#e0218a\") checked=on change=check aria-label=\"S\"\n";
    assert!(unreachable(&app("mixed", "\"macos\": {}", design, mixed))
        .iter()
        .any(|m| m.contains("macOS switches")));
}

/// Final check: a branch's control and accent go together: a prominent
/// branch with the platform's accent and a plain branch with an authored
/// one is no disabled prominent button with an authored accent.
#[test]
fn a_branch_is_judged_whole() {
    let view = "style Primary\n  buttonStyle=\"filled\"\n  accent-color=\"auto\"\n\nstyle Plain\n  buttonStyle=\"plain\"\n  accent-color=\"#e0218a\"\n\ncomponent App\n  state flag = true\n  action go\n    flag = !flag\n  view\n    button \"Post\" class=(flag ? Primary : Plain) press=go disabled=flag\n";
    assert_eq!(
        unreachable(&app("whole", "\"ios\": {}", "  ink = #000000\n", view)),
        Vec::<String>::new()
    );
}

/// Stage 8 G: an app with twenty warnings of other kinds still hears of an
/// unreachable control parameter (it comes after the cap, as one_scheme).
#[test]
fn unreachable_survives_the_warning_cap() {
    let mut view = String::from("component App\n  state on = true\n  action check(checked: bool)\n    on = checked\n  view\n    column accent-color=\"accent.brand\"\n      input type=\"checkbox\" switch checked=on change=check aria-label=\"S\"\n");
    for i in 0..25 {
        view.push_str(&format!(
            "      column role=\"dialog\" testId=\"d{i}\"\n        text \"d\"\n"
        ));
    }
    let said = unreachable(&app(
        "cap",
        "\"macos\": {}",
        "  accent.brand = #e0218a\n",
        &view,
    ));
    assert!(
        said.iter().any(|m| m.contains("macOS switches")),
        "{said:?}"
    );
}

/// The `forma-contrast` messages of a compile.
fn contrast(path: &std::path::Path) -> Vec<String> {
    let (plan, warnings) = contract::compile_path_all_warned(path, false);
    plan.unwrap_or_else(|e| panic!("{e:?}"));
    warnings
        .iter()
        .filter(|w| w.id == "forma-contrast")
        .map(|w| w.message.clone())
        .collect()
}

// @ref LLP 1116.019 D3 — a filled button keeps UIKit's white label, so a pale
// accent under one is said when the app compiles, whatever screens a drive reaches.
#[test]
fn a_pale_accent_under_a_prominent_button_is_said_once() {
    let view = "component App\n  state n = 0\n  action go\n    n = n + 1\n  view\n    column\n      button \"Save\" buttonStyle=\"bordered-prominent\" press=go\n      button \"Again\" buttonStyle=\"filled\" press=go\n";
    // 's mood journal: a deep teal in light, a pale one in dark.
    let pale = "  AccentColor = light-dark(#3c7467, #a8cac4)\n";
    let said = contrast(&app("accent-pale", "\"ios\": {}", pale, view));
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(
        said[0].starts_with(
            "`AccentColor` is 1.76:1 under a prominent button's white label in dark: below 3:1"
        ),
        "{said:?}"
    );
    // A deep accent, or no prominent button: nothing.
    let deep = "  AccentColor = light-dark(#3c7467, #2f7d6d)\n";
    assert_eq!(
        contrast(&app("accent-deep", "\"ios\": {}", deep, view)),
        Vec::<String>::new()
    );
    let plain = view
        .replace(" buttonStyle=\"bordered-prominent\"", "")
        .replace(" buttonStyle=\"filled\"", "");
    assert_eq!(
        contrast(&app("accent-plain", "\"ios\": {}", pale, &plain)),
        Vec::<String>::new()
    );
}

// The accent passes both checks at the default, and has its lowest ratio at another hue.
#[test]
fn an_accent_that_follows_a_dial_is_judged_at_its_lowest_ratio() {
    let view = "component App\n  view\n    column\n      button \"Save\" buttonStyle=\"bordered-prominent\"\n      link \"Read\" href=\"https://example.org\"\n";
    let path = app("accent-dial", "\"ios\": {}", "", view);
    let said = |words: &str| {
        let text = format!("forma t\n\ndials\n  hue: number = 295  in 0..360  step=1{words}\n\ntheme\n  AccentColor = light-dark(oklch(0.54 0.13 hue), oklch(0.66 0.15 hue))\n");
        std::fs::write(path.with_file_name("app.forma"), text).unwrap();
        contrast(&path)
    };
    assert_eq!(said(""), Vec::<String>::new());
    let said = said("  runtime");
    assert_eq!(said.len(), 2, "{said:?}");
    for expected in [
        "2.75:1 under a prominent button's white label in dark at hue=191:",
        "4.47:1 as a link's text on the page in light at hue=186:",
    ] {
        assert!(said.iter().any(|s| s.contains(expected)), "{said:?}");
    }
}

// WCAG asks 4.5:1 of text, and a link is text in the accent, so an accent that passes under a
// white label can fail there.
#[test]
fn a_pale_accent_on_a_links_text_is_said_with_its_contrast() {
    let view =
        "component App\n  view\n    column\n      link \"Next\" href=\"https://example.org\"\n";
    let on =
        |targets: &str, design: &str, view: &str| contrast(&app("link", targets, design, view));
    let pale = "  AccentColor = #e8833a\n";
    let said = on("\"web\": {}", pale, view);
    assert_eq!(said.len(), 1, "{said:?}");
    assert!(
        said[0].starts_with(
            "`AccentColor` is 2.71:1 as a link's text on the page in light: below 4.5:1"
        ),
        "{said:?}"
    );
    let dark = on(
        "\"web\": {}",
        "  AccentColor = light-dark(#0b66d6, #0b3d91)\n",
        view,
    );
    assert!(dark[0].contains("in dark: below 4.5:1"), "{dark:?}");
    // One accent on a page with two sides is read on both.
    let single = on(
        "\"web\": {}",
        "  Canvas = light-dark(#ffffff, #121212)\n  AccentColor = #0b3d91\n",
        view,
    );
    assert!(
        single
            .first()
            .is_some_and(|s| s.contains("in dark: below 4.5:1")),
        "{single:?}"
    );
    // A color that only one class or state gives leaves the accent for the rest. The line is the
    // link's, not its class's.
    let ink = "\nstyle Ink\n  color=\"#123456\"\n\nstyle Plain\n  opacity=1\n";
    for (state, class, style) in [
        (
            "  state on = false\n  action flip\n    on = !on\n",
            "(on ? Ink : Plain)",
            ink,
        ),
        ("", "Lit", "\nstyle Lit\n  :hover\n    color=\"#123456\"\n"),
    ] {
        let part = view
            .replace("  view", &format!("{state}  view"))
            .replace("href", &format!("class={class} href"));
        let line = 1 + part.lines().position(|l| l.contains("link ")).unwrap();
        let said = on("\"web\": {}", pale, &format!("{part}{style}"));
        assert_eq!(said.len(), 1, "{class}: {said:?}");
        assert!(
            said[0].ends_with(&format!("(the first at line {line})")),
            "{class}: {said:?}"
        );
    }
    let grounded = "  Canvas = #000000\n  AccentColor = #e8833a\n";
    for (targets, design, view) in [
        (
            "\"web\": {}",
            "  AccentColor = light-dark(#0b66d6, #68a5fe)\n",
            view.to_owned(),
        ),
        ("\"web\": {}", grounded, view.to_owned()),
        ("\"macos\": {}", pale, view.to_owned()),
        (
            "\"web\": {}",
            pale,
            view.replace("href", "color=\"#123456\" href"),
        ),
        (
            "\"web\": {}",
            pale,
            format!(
                "style Ink\n  color=\"#123456\"\n\n{}",
                view.replace("href", "class=Ink href")
            ),
        ),
        (
            "\"web\": {}",
            pale,
            view.replace("href", "role=\"button\" href"),
        ),
        (
            "\"web\": {}",
            pale,
            view.replace(
                "link \"Next\" href=\"https://example.org\"",
                "text \"Next\"",
            ),
        ),
    ] {
        assert_eq!(
            on(targets, design, &view),
            Vec::<String>::new(),
            "{design}{view}"
        );
    }
}

#[test]
fn a_sidebar_requires_a_tablist_and_an_apple_presenter() {
    let view = r#"type Page = { platform: string }

component App:
  resource page = exactPage() as shape Page
  state tab = "one"
  action pick(name: string):
    tab = name
  view:
    row role="tablist" toolbarPlacement="sidebar-adaptable":
      button "One" role="tab" aria-selected=(tab == "one") press=pick("one")
      button "Two" role="tab" aria-selected=(tab == "two") press=pick("two")
"#;
    let path = app("sidebar-tabs", "", "", view);
    let check = |host| contract::compile_path_ported_for_target(&path, host);
    let refused = |host, fix: &str| {
        let errors = check(host).err().expect("unsupported sidebar");
        assert!(
            (errors.iter()).any(|e| e.message.contains(fix) && e.span.line == 9),
            "{errors:?}"
        );
    };
    for host in ["ios", "macos"] {
        check(host).unwrap();
    }
    for host in ["android", "windows", "linux", "web"] {
        refused(host, "requires iOS or macOS");
    }
    let chosen = r#"toolbarPlacement=(page.platform == "ios" || page.platform == "macos" ? "sidebar-adaptable" : "")"#;
    let written = view.replace(r#"toolbarPlacement="sidebar-adaptable""#, chosen);
    std::fs::write(&path, written).unwrap();
    for host in ["ios", "macos", "android", "windows", "linux", "web"] {
        check(host).unwrap();
    }
    std::fs::write(&path, view.replace("row role=\"tablist\"", "row")).unwrap();
    refused("ios", "needs the root");
    let favorites = include_str!("../../../../apps/duo-lab/favorites.contract");
    std::fs::write(&path, favorites).unwrap();
    use exact_core_plan::BindingKey;
    let positions = |plan: &exact_plan::Plan| {
        plan.bindings
            .iter()
            .filter(|b| b.is_style(exact_kernel_style::StyleId::PositionType))
            .map(|b| b.direct_text(plan).unwrap().to_owned())
            .collect::<Vec<_>>()
    };
    let ios = || {
        let contract::PortCompiled::Ordinary(plan, _) = check("ios").unwrap() else {
            unreachable!()
        };
        positions(&plan)
    };
    let mut expected = positions(&contract::compile(favorites).unwrap());
    expected.push("absolute".into());
    assert_eq!(ios(), expected);
    *expected.last_mut().unwrap() = "relative".into();
    for attrs in [
        r#"position="relative" toolbarPlacement="sidebar""#,
        r#"toolbarPlacement="sidebar" position="relative""#,
    ] {
        let explicit = favorites.replace(r#"toolbarPlacement="sidebar""#, attrs);
        std::fs::write(&path, explicit).unwrap();
        assert_eq!(ios(), expected);
    }
    std::fs::write(&path, favorites).unwrap();
    for host in ["macos", "android", "windows", "linux", "web"] {
        let errors = check(host).err().expect("unsupported sections");
        assert!(
            errors.iter().any(|e| e.message.contains("requires iOS 18")),
            "{errors:?}"
        );
    }
}

#[test]
fn search_placement_requires_one_editor_and_an_apple_presenter() {
    let view = r#"component App:
  state all = false
  action toggle:
    all = !all
  view:
    column:
      input id="q" type="search" aria-label="Find"
      button "All decks" aria-pressed=all aria-controls="q" toolbarPlacement="search" press=toggle
"#;
    let path = app("search", "", "", view);
    let check = |host| contract::compile_path_ported_for_target(&path, host);
    for host in ["ios", "macos"] {
        check(host).unwrap();
    }
    let refused = |host| {
        let errors = check(host).err().expect("unsupported search placement");
        assert!(
            errors
                .iter()
                .any(|e| e.message.contains("toolbarPlacement") && e.span.line == 8),
            "{errors:?}"
        );
    };
    for host in ["android", "windows", "linux", "web"] {
        refused(host);
    }
    for invalid in [
        view.replace("aria-controls=\"q\"", ""),
        view.replace("id=\"q\"", "id=\"other\""),
        view.replace("type=\"search\"", "type=\"text\""),
        view.replace("aria-pressed=all", ""),
        format!("{view}      input id=\"q\" type=\"search\" aria-label=\"Other\"\n"),
    ] {
        std::fs::write(&path, invalid).unwrap();
        refused("macos");
    }
    let bottom = view.replace(
        r#"toolbarPlacement="search""#,
        r#"toolbarPlacement=(all ? "bottom" : "")"#,
    );
    std::fs::write(&path, bottom).unwrap();
    check("web").unwrap();
    let scopes = r#"component App:
  state scope = "one"
  action choose(value: string):
    scope = value
  view:
    column:
      input id="q" type="search" aria-label="Find"
      select value=scope change=choose aria-controls="q" aria-label="Search in" toolbarPlacement="search":
        option "One" value="one"
        option "All" value="all"
"#;
    std::fs::write(&path, scopes).unwrap();
    for host in ["ios", "macos"] {
        check(host).unwrap();
    }
    refused("web");
    std::fs::write(
        &path,
        scopes.replace("value=scope change=choose", "bind=scope"),
    )
    .unwrap();
    check("ios").unwrap();
    refused("android");
    // Segments can show one scope as unavailable. The search bar of an iOS header cannot.
    let indexing = scopes.replace("value=\"all\"", "value=\"all\" disabled=(scope == \"one\")");
    let header = indexing
        .replace("    column:\n", "    header:\n      row:\n")
        .replace("      input", "        input")
        .replace("      select", "        select")
        .replace("        option", "          option");
    for (text, host) in [(&indexing, "ios"), (&indexing, "macos"), (&header, "macos")] {
        std::fs::write(&path, text).unwrap();
        check(host).unwrap();
    }
    for text in [header.clone(), header.replace(" disabled=", " inert=")] {
        std::fs::write(&path, &text).unwrap();
        let errors = check("ios")
            .err()
            .expect("an iOS header disabled one scope");
        assert!(errors[0]
            .message
            .contains("cannot show \"All\" as unavailable"));
        assert_eq!(errors[0].span.line, 11);
    }
    let late = header.replace(" disabled=(scope == \"one\")", "").replace(
        "toolbarPlacement=\"search\"",
        "toolbarPlacement=\"search\" searchScopeActivation=\"text-entry\"",
    );
    assert_ne!(late, header);
    std::fs::write(&path, late).unwrap();
    check("ios").unwrap();
    let errors = check("macos")
        .err()
        .expect("the Mac took an iOS activation");
    assert!(
        errors[0].message.contains("searchScopeActivation"),
        "{errors:?}"
    );
    let left_out = header.replace(
        "          option \"All\" value=\"all\" disabled=(scope == \"one\")",
        "          if scope == \"one\":\n            option \"All\" value=\"all\"",
    );
    assert_ne!(left_out, header);
    std::fs::write(&path, left_out).unwrap();
    check("ios").unwrap();
    for invalid in [
        scopes.replace("value=\"one\"", "value=\"all\""),
        scopes.replace("change=choose", ""),
        scopes.replace(
            r#"toolbarPlacement="search""#,
            r#"toolbarPlacement=(scope == "one" ? "search" : "")"#,
        ),
        scopes.replace("select value", "select multiple=true value"),
        scopes.replace(
            "option \"One\" value=\"one\"",
            "option value=\"one\":\n          text \"One\"\n          text \"This folder\"",
        ),
    ] {
        std::fs::write(&path, invalid).unwrap();
        refused("ios");
    }
}

#[test]
fn only_the_search_of_an_ios_header_opens_and_closes_apart_from_its_field() {
    let view = r#"component App:
  state pad = false
  action changed(e: ToggleEvent):
    pad = e.newState == "open"
  action done:
    if pad:
      close("q")
  view:
    column:
      header:
        input id="q" type="search" aria-label="Find" toggle=changed
      button "Done" press=done
"#;
    let path = app("header-search-toggle", "", "", view);
    let refused = |source: &str, host: &str, line: u32, fix: &str| {
        std::fs::write(&path, source).unwrap();
        let errors = contract::compile_path_ported_for_target(&path, host)
            .err()
            .expect("a search that never opens compiled");
        assert!(
            errors[0].message.contains(fix) && errors[0].span.line == line,
            "{host}: {errors:?}"
        );
    };
    contract::compile_path_ported_for_target(&path, "ios").unwrap();
    let silent = view.replace(" toggle=changed", "");
    for other in [
        r#"component Ask:
  action done:
    close("q")
  view:
    column:
      dialog id="q" aria-label="Find":
        button "Done" press=done
component App:
  state pad = false
  view:
    column:
      if pad:
        Ask()
      else:
        input id="q" type="search" aria-label="Find"
"#,
        r#"component App:
  state open = false
  action changed(e: ToggleEvent):
    open = e.newState == "open"
  view:
    column:
      button "Show" popovertarget="q"
      input id="q" popover="auto" aria-label="Find" toggle=changed
"#,
        r#"component App:
  state open = false
  action changed(e: ToggleEvent):
    open = e.newState == "open"
  view:
    column:
      button "Show" popovertarget="q"
      input id="q" popover=(open ? "manual" : "auto") aria-label="Find" toggle=changed
"#,
    ] {
        std::fs::write(&path, other).unwrap();
        contract::compile_path_ported_for_target(&path, "web").unwrap();
    }
    let heard = view.replace("close(\"q\")", "pad = false");
    for host in ["android", "linux", "macos", "web", "windows"] {
        refused(&silent, host, 7, "Use `blur(\"q\")`");
        refused(&heard, host, 11, "Remove toggle");
    }
    refused(
        &silent.replace("header:", "row:"),
        "ios",
        7,
        "Use `blur(\"q\")`",
    );
    refused(
        &heard.replace("header:", "row:"),
        "ios",
        11,
        "in a route's `header`",
    );
}

#[test]
fn a_selection_action_follows_an_observed_paragraph_on_ios() {
    let view = r#"component App:
  state passage = "生と生"
  state selected = ""
  action capture(e: Selection):
    selected = e.text
  action save:
    passage = selected
  view:
    column:
      text passage user-select="text" selectionchange=capture
      button "Save word" press=save -exact-menu="selection"
"#;
    let path = app("paragraph-action", "", "", view);
    contract::compile_path_ported_for_target(&path, "ios").unwrap();
    let article = view
        .replace(r#" user-select="text""#, "")
        .replace("column:", r#"article user-select="text":"#);
    std::fs::write(&path, &article).unwrap();
    contract::compile_path_ported_for_target(&path, "ios").unwrap();
    for (host, source, remedy) in [
        ("macos", view.to_owned(), "requires iOS"),
        (
            "ios",
            article.replace(" selectionchange", r#" user-select="none" selectionchange"#),
            "user-select",
        ),
        ("web", view.to_owned(), "requires iOS"),
        (
            "ios",
            view.replace(" selectionchange=capture", ""),
            "selectionchange",
        ),
        (
            "ios",
            view.replace(" user-select=\"text\"", ""),
            "user-select",
        ),
    ] {
        std::fs::write(&path, source).unwrap();
        let errors = contract::compile_path_ported_for_target(&path, host)
            .err()
            .unwrap();
        assert!(
            errors.iter().any(|e| e.id == "lower-menu-placement"
                && e.message.contains("-exact-menu")
                && e.message.contains(remedy)),
            "{errors:?}"
        );
    }
}

#[test]
fn a_selection_action_follows_the_editor_it_names() {
    let view = r#"component App:
  state word = "生と生"
  action edit:
    word = ""
  view:
    column:
      input id="word" bind=word aria-label="Word"
      button "Edit Reading" aria-controls="word" -exact-menu="selection" press=edit
      button "Look Up" aria-controls="word" -exact-menu="selection" press=edit
      textarea id="note" bind=word aria-label="Note"
      button "Quote" aria-controls="note" -exact-menu="selection" press=edit
"#;
    let path = app("selection-action", "", "", view);
    let refused = |source: &str, host: &str, line: u32, fix: &str| {
        std::fs::write(&path, source).unwrap();
        let errors = contract::compile_path_ported_for_target(&path, host)
            .err()
            .expect("a misplaced selection action compiled");
        assert!(
            errors.iter().any(|e| e.id == "lower-menu-placement"
                && e.message.contains(fix)
                && e.span.line == line),
            "{host}: {errors:?}"
        );
    };
    for host in ["ios", "macos"] {
        contract::compile_path_ported_for_target(&path, host).unwrap();
    }
    for host in ["android", "windows", "linux", "web"] {
        refused(view, host, 8, "requires iOS or macOS");
    }
    // The menu item can take the button's place, under the same rules.
    let only = view.replace(r#""selection""#, r#""selection only""#);
    std::fs::write(&path, &only).unwrap();
    for host in ["ios", "macos"] {
        contract::compile_path_ported_for_target(&path, host).unwrap();
    }
    refused(
        &only,
        "web",
        8,
        r#""selection only"` requires iOS or macOS"#,
    );
    let other = only.replacen(r#"aria-controls="word""#, r#"aria-controls="note""#, 1);
    refused(&other, "ios", 8, "directly before it");
    let shown = only.replacen("press=edit", r#"display="flex" press=edit"#, 1);
    refused(
        &shown,
        "ios",
        8,
        r#"write a condition, as in `display=(ready ? "flex" : "none")`"#,
    );
    // The remedies compile. An `if` around the button alone parts it from its field.
    let (field, quote) = ("      textarea", "      button \"Quote\"");
    let alone = only.replacen(quote, &format!("      if word != \"\":\n  {quote}"), 1);
    refused(&alone, "ios", 12, "directly before it");
    let together = only
        .replacen(field, &format!("      if word != \"\":\n  {field}"), 1)
        .replacen(quote, &format!("  {quote}"), 1);
    let dimmed = only.replacen("press=edit", r#"disabled=(word == "") press=edit"#, 1);
    let display =
        |value: &str| only.replacen("press=edit", &format!("display={value} press=edit"), 1);
    let hidden = [
        r#"(word == "" ? "none" : "flex")"#,
        r#"(word == "" ? "none" : none)"#,
        r#""none""#,
    ]
    .map(display);
    for remedy in [together, dimmed].into_iter().chain(hidden) {
        std::fs::write(&path, remedy).unwrap();
        for host in ["ios", "macos"] {
            contract::compile_path_ported_for_target(&path, host).unwrap();
        }
    }
    // The condition is checked as any other `display`, and only the compiler computes a placement.
    let refused_ids = |source: &str| {
        std::fs::write(&path, source).unwrap();
        let errors = contract::compile_path_ported_for_target(&path, "ios")
            .err()
            .unwrap();
        errors.iter().map(|e| e.id.to_string()).collect::<Vec<_>>()
    };
    let word = display(r#"(word == "" ? "gone" : "flex")"#);
    assert_eq!(refused_ids(&word), ["lower-attr-value"]);
    let computed = r#"(word == "" ? "selection" : "selection only")"#;
    let computed = only.replacen(r#""selection only""#, computed, 1);
    assert_eq!(refused_ids(&computed), ["lower-menu-placement"]);
    let input = r#"input id="word" bind=word"#;
    let single = view.replacen(
        input,
        r#"input id="word" type="email" multiple=false bind=word"#,
        1,
    );
    std::fs::write(&path, single).unwrap();
    contract::compile_path_ported_for_target(&path, "ios").unwrap();
    for (from, to) in [
        (
            input,
            r#"input id="word" type="email" multiple=true bind=word"#,
        ),
        (input, r#"input id="word" type="email" multiple bind=word"#),
        (
            input,
            r#"input id="word" type=(word == "" ? "email" : "text") value=word change=edit"#,
        ),
        (input, r#"input bind=word"#),
        (input, r#"input id="other" bind=word"#),
        (input, r#"input id="word" type="search" bind=word"#),
        (input, r#"input id="word" type="password" bind=word"#),
        (input, r#"text word id="word""#),
        (r#"aria-controls="word" "#, ""),
        (r#"aria-controls="word""#, r#"aria-controls="note""#),
    ] {
        refused(&view.replacen(from, to, 1), "ios", 8, "directly before it");
    }
    // The word on another input does not count.
    let files = r#"  action pick(files: Picked[]):
    word = ""
  view:
    column:
      input type="file" multiple change=pick aria-label="Files"
"#;
    let beside = view.replacen("  view:\n    column:\n", files, 1);
    std::fs::write(&path, beside).unwrap();
    contract::compile_path_ported_for_target(&path, "ios").unwrap();
    let apart = view.replacen("      button", "      text word\n      button", 1);
    refused(&apart, "macos", 9, "directly before it");
    for placement in [
        "selection separator",
        "edit selection",
        " selection",
        "only selection",
    ] {
        let source = view.replace(r#""selection""#, &format!("{placement:?}"));
        refused(
            &source,
            "ios",
            8,
            "`status`, `selection` or `selection only` alone",
        );
    }
}

#[test]
fn bar_axis_requires_an_ios_bar_item() {
    let view = r#"routes nav:
  home "/"
component App:
  state reset = false
  action play:
    reset = !reset
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          header:
            h2 "Review"
            button "12 of 40" press=play -exact-bar-axis="horizontal-only"
          row role="toolbar" toolbarPlacement="bottom":
            button "Play" press=play -exact-bar-axis=(reset ? "automatic" : "vertical-preferred")
"#;
    let path = app("bar-axis", "", "", view);
    let check = |host| contract::compile_path_ported_for_target(&path, host);
    let (plan, map) = contract::compile_path_source_mapped(&path, view).unwrap();
    for &host in contract::MODULE_TARGETS {
        let saved = contract::check_plan_target(&plan, host, None, &path);
        if host == "ios" {
            check(host).unwrap();
            saved.unwrap();
        } else {
            let errors = check(host).err().expect("unsupported bar axis");
            assert!(errors[0].message.contains("-exact-bar-axis"), "{errors:?}");
            let built = contract::check_plan_target(&plan, host, Some(&map), &path).unwrap_err();
            assert_eq!(built[0].span.line, 13);
            assert_eq!(saved.unwrap_err()[0].message, built[0].message);
        }
    }
    for invalid in [
        view.replace("horizontal-only", "vertical-only"),
        view.replace("vertical-preferred", "vertcal-preferred"),
    ] {
        std::fs::write(&path, invalid).unwrap();
        let errors = check("ios").err().expect("invalid bar axis");
        assert!(
            errors[0].message.contains(
                r#"`-exact-bar-axis` takes "automatic", "horizontal-only" or "vertical-preferred""#
            ),
            "{errors:?}"
        );
    }
    for invalid in [
        view.replace("role=\"toolbar\" ", ""),
        view.replace("header:", "text \"Before\"\n          header:"),
        view.replace("button \"12 of 40\" press=play", "button \"12 of 40\""),
        view.replace("button \"Play", "column:\n              button \"Play"),
        view.replace("button \"Play", "text \"Other\"\n            button \"Play"),
        format!("{view}          text \"After\"\n"),
        view.replace("header:", "header appearance=\"none\":"),
        view.replace(
            "button \"12",
            "dialog aria-label=\"Actions\":\n              button \"12",
        ),
        view.replace(
            "button \"12",
            "column popover=\"auto\":\n              button \"12",
        ),
        view.replace("header:", "column:"),
    ] {
        std::fs::write(&path, &invalid).unwrap();
        let errors = check("ios").err().unwrap_or_else(|| panic!("{invalid}"));
        assert!(
            errors.iter().any(|e| e.message.contains("-exact-bar-axis")),
            "{errors:?}"
        );
    }
}

#[test]
fn only_an_ios_route_shows_the_title_of_its_back_control() {
    let path = std::path::Path::new("app.contract");
    let view = r#"type Page = { platform: string }
routes nav:
  home "/":
    edit "/edit"
component App:
  resource page = exactPage() as shape Page
  state draft = false
  action cancel:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationBackDisplay="text":
          header:
            button "Cancel" id="back" press=cancel
            h2 "Sentence"
          text "Body"
"#;
    let (plan, map) = contract::compile_path_source_mapped(path, view).unwrap();
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        if host == "ios" {
            built.unwrap();
            saved.unwrap();
            continue;
        }
        let built = built.unwrap_err();
        assert_eq!(built[0].span.line, 13);
        assert!(built[0].message.contains("navigationBackDisplay"));
        assert_eq!(saved.unwrap_err()[0].message, built[0].message);
    }
    let display = r#" navigationBackDisplay="text""#;
    let root = (view.replace(display, "")).replace(
        r#"navigationBack="back""#,
        r#"navigationBack="back" navigationBackDisplay="text""#,
    );
    contract::compile(&root).unwrap();
    for manual in [view, &root] {
        contract::compile(&manual.replace(r#" navigationKey=`${top(nav).id}`"#, "")).unwrap();
    }
    let (prefix, _) = view.split_once("        column").unwrap();
    let arms = format!(
        r#"{prefix}        if page.platform == "ios":
          column navigationKey=`${{e.id}}` navigationBackDisplay="text":
            text "Editor"
        else:
          column navigationKey=`${{e.id}}`:
            text "Editor"
"#
    );
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, arms);
    for host in ["ios", "android", "macos"] {
        let admitted = session.check_target(path, Some(host), &mut Default::default());
        assert!(admitted.is_ok(), "{host}: {:?}", admitted.err());
    }
    let chosen = r#" navigationBackDisplay=(draft ? "text" : "automatic")"#;
    contract::compile(&view.replace(display, chosen)).unwrap();
    for (bad, reason) in [
        (view.replace(r#"="text""#, r#"="title""#), "takes \"text\""),
        (
            view.replace(display, &chosen.replace("automatic", "chevron")),
            "takes \"text\"",
        ),
        (
            (view.replace(display, "")).replace("header:", &format!("header{display}:")),
            "belongs on a route",
        ),
        (
            format!(
                "component App:\n  view:\n    main:\n      column navigationKey=\"1\"{display}\n"
            ),
            "belongs on a route",
        ),
    ] {
        let error = contract::compile(&bad).unwrap_err().to_string();
        assert!(error.contains(reason), "{error}");
    }
}
