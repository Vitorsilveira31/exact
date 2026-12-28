use super::super::{api, compile};
use super::open;

const COLLECTION_REMINDER: &str = r#"use scheduleLocal as post from "@exact/notifications"
routes nav:
  home "/":
    note "/notes/:id"
type Note = { id: string, title: string }
collection notes: Note key id origin:
  order (id)
component Notes:
  action remind:
    post(id="one", title="Review", tapUrl=path("note", "42"))
  action follow(url: string):
    nav = go(nav, url)
  view:
    column navigationKey=`${top(nav).id}` navigate=follow:
      button "Remind" press=remind
      list virtualized=true height=200 estimated-item-height=48:
        for n in notes:
          row height=48:
            text n.title
"#;

fn reminder_app() -> tempfile::TempDir {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let manifest = serde_json::json!({
        "app":{"id":"org.example.notes","name":"Notes"},
        "packages":["@exact/notifications"],
        "grants":["notifications.deliver","clipboard.write"]
    });
    std::fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    dir
}

fn collection_reminder(source: &str) -> Result<api::Provider, String> {
    let dir = reminder_app();
    let root = dir.path();
    std::fs::write(root.join("app.contract"), source).unwrap();
    let (app, plan, _) = compile(root, false, None)?;
    Ok(app.provider(&plan))
}

#[test]
fn seeded_collection_reminder_can_handle_external_navigation() {
    assert_eq!(
        collection_reminder(COLLECTION_REMINDER).unwrap(),
        api::Provider::Providers
    );
    let untargeted = COLLECTION_REMINDER.replace(", tapUrl=path(\"note\", \"42\")", "");
    let reason = collection_reminder(&untargeted).unwrap_err();
    assert!(reason.contains("Navigate"), "{reason}");
}

#[test]
fn seeded_collection_reminder_checks_menus_and_shortcuts() {
    let with = |control: &str| {
        let list = format!("{control}\n      list virtualized");
        collection_reminder(&COLLECTION_REMINDER.replace("list virtualized", &list))
    };
    let menu = r#"button "Options" popovertarget="menu"
      text "Notes" contextmenu=remind contextPopover="menu"
      column id="menu" popover="auto" role="menu" position="absolute":
        button "Remind" role="menuitem" press=remind"#;
    assert_eq!(with(menu).unwrap(), api::Provider::Providers);
    let reason = with(r#"text "Notes" aria-keyshortcuts="Escape""#).unwrap_err();
    assert!(reason.contains("shortcut"), "{reason}");
}

#[test]
fn seeded_an_app_with_a_native_module_may_have_context_menus() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    std::fs::write(root.join("app.json"), r#"{"app":{"id":"org.example.notes","name":"Notes"},"packages":["@exact/notifications"],"grants":["notifications.deliver"]}"#).unwrap();
    std::fs::write(
        root.join("app.contract"),
        r#"use cancelLocal from "@exact/notifications"
component Notes:
  action clear:
    cancelLocal(id="one")
  view:
    text "Reminder" contextmenu=clear
"#,
    )
    .unwrap();
    let (app, plan, _) = compile(root, false, None).unwrap();
    assert_eq!(app.provider(&plan), api::Provider::Providers);
}

#[test]
fn seeded_apps_with_packages_and_collections_may_have_a_status_item() {
    let item = r#"button "Notes" -exact-menu="status" title="2 due" popovertarget="tools"
      column id="tools" popover="auto" role="menu" position="absolute":
        button "Remind" role="menuitem" press=remind
      list virtualized"#;
    let collection = COLLECTION_REMINDER.replace("list virtualized", item);
    let ordinary = |source: &str| {
        let types = source.find("type Note").unwrap()..source.find("component Notes").unwrap();
        let list = source.find("      list virtualized").unwrap();
        format!("{}{}", &source[..types.start], &source[types.end..list])
    };
    for source in [collection.clone(), ordinary(&collection)] {
        let provider = collection_reminder(&source);
        assert_eq!(provider.unwrap(), api::Provider::Providers);
        // Spaces around a word change nothing.
        let spaced = source.replace("\"status\"", "\" status \"").replace(
            "column navigationKey",
            "column -exact-menu-remove=\" status-quit \" navigationKey",
        );
        let provider = collection_reminder(&spaced);
        assert_eq!(provider.unwrap(), api::Provider::Providers);
        // Without a menu bar, a tooltip in the page is still refused.
        let tooltip = source.replace("\"Remind\" press", "\"Remind\" title=\"Later\" press");
        assert_ne!(tooltip, source);
        let reason = collection_reminder(&tooltip).unwrap_err();
        assert!(reason.contains("title"), "{reason}");
    }
}

#[test]
fn seeded_linux_reminder_presenters_match_the_sdk() {
    use std::fs;
    for (collection, script, lock) in [
        (false, false, "Provider.lock"),
        (true, false, "origin-Provider.lock"),
        (false, true, "script-Provider.lock"),
        (true, true, "script-origin-Provider.lock"),
    ] {
        let dir = reminder_app();
        let root = dir.path();
        let mut source = COLLECTION_REMINDER.to_owned();
        if !collection {
            source.truncate(source.find("      list virtualized").unwrap());
            source.replace_range(
                source.find("type Note").unwrap()..source.find("component Notes").unwrap(),
                "",
            );
        }
        if script {
            fs::write(
                root.join("app.ts"),
                "export const heading = (s: string) => s.trim();",
            )
            .unwrap();
            source = source
                .replace(
                    "  action remind:",
                    "  resource summary = heading(\"42\") as shape string else empty()\n  action remind:",
                )
                .replace("title=\"Review\"", "title=summary");
        }
        let build = |body: &str| {
            fs::write(root.join("app.contract"), body).unwrap();
            compile(root, false, None)
        };
        let row = api::providers::WindowServices::select(true, collection, script);
        assert_eq!(row.lock, lock);
        assert_eq!(row.features.contains(&"origin"), collection);
        assert_eq!(row.features.contains(&"script"), script);
        assert!(!row.commands());
        let accepted = build(&source);
        if script && exact_js_ts_build::Tools::resolve().is_err() {
            assert!(accepted.err().unwrap().contains("EXACT_TS_TOOLS_DIR"));
        } else {
            let (app, plan, _) = accepted.unwrap();
            let linked = api::providers::WindowServices::for_app(&app, &plan).unwrap();
            assert_eq!(linked.lock, lock);
        }
        let page = "type Page = { hasFocus: bool }\ncomponent Notes:\n  resource page = exactPage() as shape Page";
        let network = "source fetch() -> number:\n  url \"https://example.org/count\"\ncomponent Notes:\n  resource count = fetch() as shape number";
        for (part, variant) in [
            (
                "commands",
                source.replace("press=remind", "press=remind title=\"Post\""),
            ),
            (
                "copyText",
                source.replace("  action remind:", "  action remind:\n    copyText(\"42\")"),
            ),
            ("exactPage", source.replace("component Notes:", page)),
            ("network", source.replace("component Notes:", network)),
        ] {
            let reason = build(&variant)
                .err()
                .expect("unsupported reminder combination");
            assert!(
                reason.contains("scheduleLocal")
                    && reason.contains(part)
                    && reason.contains("omit"),
                "{lock} with {part} gave {reason:?}"
            );
        }
        // A press reads the clipboard beside a reminder.
        fs::write(
            root.join("app.json"),
            r#"{"app":{"id":"org.example.notes","name":"Notes"},"packages":["@exact/clipboard","@exact/notifications"],"grants":["notifications.deliver","clipboard.read","clipboard.write"]}"#,
        )
        .unwrap();
        let reading = source
            .replace("component Notes:", "component Notes:\n  mutation pasted as shape ClipboardText\n  action paste:\n    send pasted = readText()")
            .replace("button \"Remind\"", "button \"Paste\" press=paste\n      button \"Remind\"");
        let reading = format!("use readText, ClipboardText from \"@exact/clipboard\"\n{reading}");
        if !script || exact_js_ts_build::Tools::resolve().is_ok() {
            let (app, plan, _) = build(&reading).unwrap();
            open(&app, &plan, root).unwrap();
        }
    }
}
