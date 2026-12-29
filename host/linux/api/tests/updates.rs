//! Which updates an installed Linux app opens. Its window is one program for every app of its
//! provider, not one linked for a plan, so an update can show whatever a new app can show.
//! `package::decode`, which checks a signed release before it is stored, takes this path.
use exact_linux_api as api;

/// Opens an update whose build described the app but did not check the view.
fn open(view: &str) -> Result<(), String> {
    let plan = |view: &str| {
        let source = format!("component App:\n  view:\n    column:\n      {view}\n");
        contract::compile(&source).unwrap()
    };
    let dir = tempfile::tempdir().unwrap();
    let app = r#"{"app": {"id": "test.app", "name": "Test"}}"#;
    std::fs::write(dir.path().join("app.json"), app).unwrap();
    let app = api::describe(dir.path(), &plan("text \"Old\""), false)?;
    let package = api::encode_update(&app, &plan(view))?;
    api::decode_desktop::<false, false>(&package).map(drop)
}

#[test]
fn an_update_opens_only_with_what_the_window_shows() {
    for view in [
        "text \"New\"",
        "input aria-label=\"Name\"",
        "input type=\"date\" aria-label=\"Day\"",
        "text:\n        text \"a\"\n        text \"b\" padding-left=4",
    ] {
        assert_eq!(open(view), Ok(()), "{view}");
    }
    let video = open("video src=\"/a.mp4\" width=20 height=20").unwrap_err();
    assert!(video.contains("video"), "{video}");
    let popover = open("div popover=\"auto\" id=\"p\":\n        text \"b\"").unwrap_err();
    assert!(popover.contains("menus"), "{popover}");
}

/// GTK marks the suggestions of a slider and has none for a text field.
#[test]
fn an_update_has_suggestions_for_a_slider_alone() {
    let input = |kind: &str| {
        open(&format!(
            "input type=\"{kind}\" list=\"goals\" aria-label=\"Minutes\"
      datalist id=\"goals\":
        option value=\"5\""
        ))
    };
    input("range").unwrap();
    let refused = input("text").unwrap_err();
    assert!(refused.contains("the property `list`"), "{refused}");
}
