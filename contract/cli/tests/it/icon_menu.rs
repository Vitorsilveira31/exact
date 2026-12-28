//! Where `-exact-menu` places a command: the menu of the app's icon (LLP 1133.023 D1), and the place
//! of another command (LLP 1253.001 D1).

use exact_core_plan::{native_tables::literal_string, BindingKey};
use exact_kernel_style::{PropId, StyleId};

fn placement(tag: &str, value: &str) -> Result<String, String> {
    let link = if tag == "link" { "href=\"/\"" } else { "" };
    let source =
        format!("component App:\n  view:\n    {tag} \"Review\" {link} -exact-menu=\"{value}\"\n");
    let plan = contract::compile(&source).map_err(|errors| format!("{errors:?}"))?;
    let bound = plan
        .bindings
        .iter()
        .find(|b| b.is_prop(PropId::MenuPlacement))
        .unwrap();
    Ok(literal_string(&plan, bound.expr).unwrap().to_owned())
}

#[test]
fn icon_and_dock_name_one_menu_which_also_takes_links() {
    for (value, carried) in [
        ("icon", "dock"),
        ("dock", "dock"),
        (" file  icon ", "file dock"),
        (
            "icon separator menu(My icon  menu)",
            "dock separator menu(My icon  menu)",
        ),
    ] {
        assert_eq!(
            placement("button", value).as_deref(),
            Ok(carried),
            "{value}"
        );
    }
    for value in ["icon", "dock"] {
        assert_eq!(placement("link", value).as_deref(), Ok("dock"));
    }
    for (tag, value) in [
        ("button", "icon dock"),
        ("button", "icon icon"),
        ("button", "icon search"),
        ("link", "file"),
        ("link", "file icon"),
        ("link", "status"),
        ("link", "selection"),
        ("text", "icon"),
    ] {
        let refused = placement(tag, value).unwrap_err();
        assert!(
            refused.contains("lower-menu-placement"),
            "{tag} {value}: {refused}"
        );
    }
}

const NOTES: &str = r#"type Note = {
  id: string,
  title: string,
}
collection notes: Note key id origin:
  order (id)
component Notes:
  action add:
    write notes.add(Note(title="New"))
  view:
    column:
      button "Add note" press=add -exact-menu="PLACE"
      list virtualized=true height=384 estimated-item-height=48:
        for n in notes:
          row height=48:
            text n.title
"#;

#[test]
fn an_ios_app_with_collections_refuses_icon_and_keeps_dock() {
    let dir = std::env::temp_dir().join(format!("exact3-icon-menu-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    let check = |place: &str, host: &str| {
        std::fs::write(&path, NOTES.replace("PLACE", place)).unwrap();
        contract::compile_path_ported_for_target(&path, host).map(drop)
    };
    for place in ["icon", "menu(icon)  icon", "file icon separator"] {
        let errors = check(place, "ios").unwrap_err();
        assert!(
            errors.iter().any(|e| e.id == "lower-menu-placement"
                && e.message.contains("without collections")
                && e.span.line == 12),
            "{place}: {errors:?}"
        );
        check(place, "macos").unwrap();
    }
    for place in ["dock", "menu(My icon)"] {
        check(place, "ios").unwrap();
    }
    std::fs::remove_dir_all(&dir).unwrap();
}

/// A view of buttons on `host`, or why it is refused.
fn compiled(view: &str, host: &str) -> Result<exact_plan::Plan, String> {
    let lines = view.lines().map(|line| format!("      {line}\n"));
    let source = format!(
        "component App:\n  state n = 0\n  action go:\n    n = n + 1\n  view:\n    column:\n{}",
        lines.collect::<String>()
    );
    let dir = std::env::temp_dir().join(format!(
        "exact3-placed-{}-{:?}",
        std::process::id(),
        std::thread::current().id()
    ));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    std::fs::write(&path, source).unwrap();
    let compiled = contract::compile_path_ported_for_target(&path, host);
    std::fs::remove_dir_all(&dir).unwrap();
    match compiled {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => Ok(plan),
        Ok(_) => unreachable!("no collection"),
        Err(errors) => {
            assert!(errors[0].id.starts_with("lower-menu-"), "{errors:?}");
            Err(errors[0].message.clone())
        }
    }
}

/// The placements of a view of buttons on `host`.
fn placed(view: &str, host: &str) -> Result<Vec<String>, String> {
    let plan = compiled(view, host)?;
    let mut places = Vec::new();
    for bound in plan.bindings.iter() {
        if bound.is_prop(PropId::MenuPlacement) {
            places.push(literal_string(&plan, bound.expr).unwrap().to_owned());
        }
    }
    Ok(places)
}

#[test]
fn an_alternate_follows_the_command_that_it_replaces() {
    let pair = |base: &str, keys: &str, menu: &str, held: &str| {
        format!(
            r#"button "Copy Link" -exact-menu="{base}" aria-keyshortcuts="{keys}" press=go
button "Copy Clean Link" -exact-menu="{menu}" aria-keyshortcuts="{held}" press=go"#
        )
    };
    let good = pair("edit", "Meta+Shift+C", "edit alternate", "Alt+Mod+Shift+c");
    assert_eq!(placed(&good, "macos").unwrap(), ["edit", "edit alternate"]);
    // Elsewhere both are ordinary commands, also where `Mod` is Control.
    for host in ["ios", "web", "android", "linux", "windows"] {
        assert_eq!(placed(&good, host).unwrap(), ["edit", "edit"], "{host}");
    }
    let plus = pair("view", "Meta++", "view alternate", "Meta+Alt+Plus");
    assert_eq!(placed(&plus, "macos").unwrap(), ["view", "view alternate"]);
    let titled = pair(
        "separator menu(My alternate)",
        "F5",
        "alternate menu(My alternate)",
        "Alt+F5",
    );
    assert_eq!(
        placed(&titled, "macos").unwrap(),
        [
            "separator menu(My alternate)",
            "menu(My alternate) alternate"
        ]
    );
    for (why, view) in [
        (
            "another menu",
            pair("edit", "Meta+K", "view alternate", "Meta+Alt+K"),
        ),
        (
            "another key",
            pair("edit", "Meta+K", "edit alternate", "Meta+Alt+J"),
        ),
        (
            "no Option",
            pair("edit", "Meta+K", "edit alternate", "Meta+Shift+K"),
        ),
        (
            "one more modifier",
            pair("edit", "Meta+K", "edit alternate", "Meta+Alt+Shift+K"),
        ),
        (
            "two shortcuts",
            pair("edit", "Meta+K F5", "edit alternate", "Meta+Alt+K"),
        ),
        ("no shortcut", pair("edit", "", "edit alternate", "")),
        (
            "status item",
            pair("status", "Meta+K", "status alternate", "Meta+Alt+K"),
        ),
        (
            "Dock on the base",
            pair("edit dock", "Meta+K", "edit alternate", "Meta+Alt+K"),
        ),
        (
            "separator",
            pair("edit", "Meta+K", "separator edit alternate", "Meta+Alt+K"),
        ),
        ("a first command", good.lines().last().unwrap().to_owned()),
        (
            "a third command",
            format!("{good}\n{}", good.lines().last().unwrap()),
        ),
        ("a text between", good.replacen("\n", "\ntext \"or\"\n", 1)),
        (
            "a condition",
            good.replacen("\nbutton", "\nif n > 0:\n  button", 1),
        ),
    ] {
        let refused = placed(&view, "macos").unwrap_err();
        assert!(refused.contains("remove `alternate`"), "{why}: {refused}");
    }
    for menu in [
        "alternate",
        "none alternate",
        "edit alternate alternate",
        "separator edit alternate",
        "edit icon alternate",
        "search alternate",
    ] {
        let view = pair(
            menu.trim_end_matches(" alternate"),
            "Meta+K",
            menu,
            "Meta+Alt+K",
        );
        assert!(placed(&view, "macos").is_err(), "{menu}");
    }
}

#[test]
fn only_the_mac_gives_the_place_of_a_button_to_its_menu_item() {
    let button =
        |menu: &str| format!(r#"button "Larger" -exact-menu="{menu}" display="flex" press=go"#);
    let shown = |menu: &str, host: &str| {
        let plan = compiled(&button(menu), host).unwrap();
        let mut boxes = plan.bindings.iter();
        !boxes
            .any(|b| b.is_style(StyleId::Display) && literal_string(&plan, b.expr) == Some("none"))
    };
    for (menu, carried, elsewhere) in [
        ("view only", "view only", "view"),
        (
            "only separator menu(Read only)",
            "separator menu(Read only) only",
            "separator menu(Read only)",
        ),
        ("file icon only", "file dock only", "file dock"),
    ] {
        assert_eq!(placed(&button(menu), "macos").unwrap(), [carried]);
        assert!(!shown(menu, "macos"), "{menu}");
        for host in ["ios", "web", "android"] {
            assert_eq!(placed(&button(menu), host).unwrap(), [elsewhere], "{host}");
            assert!(shown(menu, host), "{menu} on {host}");
        }
        for host in ["linux", "windows"] {
            let refused = placed(&button(menu), host).unwrap_err();
            assert!(refused.contains("page.platform"), "{menu}: {refused}");
        }
    }
    assert!(shown("menu(Read only)", "macos"));
    for menu in [
        "only",
        "none only",
        "dock only",
        "search only",
        "status only",
        "only status",
    ] {
        for host in ["macos", "ios"] {
            let refused = placed(&button(menu), host).unwrap_err();
            assert!(refused.contains("remove `only`"), "{menu}: {refused}");
        }
    }
    assert!(placed(&button("view only only"), "macos").is_err());
}
