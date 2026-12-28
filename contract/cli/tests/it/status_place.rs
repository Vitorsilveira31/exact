//! A button with `-exact-menu="status"` stands in the menu bar or the tray, so a place in the
//! window means nothing for it there.

fn app(button: &str) -> String {
    format!(
        "style Pinned:\n  position=\"relative\"\n  top=4\ncomponent App:\n  state open = true\n  action flip:\n    open = !open\n  view:\n    column:\n      button \"Item\" press=flip {button}\n"
    )
}

fn check(source: &str, target: &str) -> [Vec<contract::CompileError>; 2] {
    let path = std::path::Path::new("app.contract");
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source);
    let checked = session.check_target(path, Some(target), &mut Default::default());
    let saved = contract::compile(source).unwrap();
    let saved = contract::check_plan_target(&saved, target, None, path);
    [
        checked.map(|_| ()).err().unwrap_or_default(),
        saved.err().unwrap_or_default(),
    ]
}

#[test]
fn a_status_button_takes_no_place_in_the_window_that_shows_it_elsewhere() {
    let hosts = [
        ("macos", "the menu bar"),
        ("linux", "the tray"),
        ("windows", "the tray"),
    ];
    for (target, place) in hosts {
        for (rows, names) in [
            ("position=\"relative\"", &["position"][..]),
            ("position=(open ? \"absolute\" : \"static\")", &["position"]),
            ("right=4 bottom=\"10%\"", &["right", "bottom"]),
            ("left=0", &["left"]),
            ("inset-inline-start=4", &["inset-inline-start"]),
            ("style=Pinned", &["position", "top"]),
        ] {
            let source = app(&format!("-exact-menu=\"status\" {rows}"));
            for errors in check(&source, target) {
                for name in names {
                    let said = format!("`{target}` shows a button with `-exact-menu=\"status\"` in {place}, and it takes no room in a window. Remove `{name}`, or remove `-exact-menu` to place the button in the window.");
                    let found = errors.iter().filter(|e| e.message == said).count();
                    assert_eq!(found, 1, "{rows}: {errors:?}");
                }
            }
            // The same rows are fine on a button of the page, and one with no place is fine here.
            for button in [rows, "-exact-menu=\"status\" width=30"] {
                let errors = check(&app(button), target);
                let about = |e: &contract::CompileError| e.message.contains("in a window");
                assert!(!errors.iter().flatten().any(about), "{button}: {errors:?}");
            }
        }
    }
    // One word gives one message.
    let [checked, _] = check(&app("-exact-menu=\"status\" inset=8"), "macos");
    let said: Vec<_> = checked.iter().map(|e| &e.message).collect();
    assert!(
        said.len() == 1 && said[0].contains("Remove `inset`,"),
        "{said:?}"
    );
    let kept = app("-exact-menu=\"status\" position=\"relative\"");
    for target in ["ios", "android", "web"] {
        let errors = check(&kept, target);
        let about = |e: &contract::CompileError| e.message.contains("in a window");
        assert!(!errors.iter().flatten().any(about), "{target}: {errors:?}");
    }
}
