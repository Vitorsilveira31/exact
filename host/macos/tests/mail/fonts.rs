//! The dimensions and faces of native text in a list.

use super::*;

#[test]
#[ignore = "checks native text dimensions and face selection on macOS"]
fn list_fonts_on_appkit() {
    exercise_list_fonts(true);
}

#[test]
#[ignore = "checks native font layout with the worker disabled"]
fn list_fonts_on_main() {
    exercise_list_fonts(false);
}

fn exercise_list_fonts(worker: bool) {
    let ws = workspace_root();
    let app = tempfile::tempdir().unwrap();
    let dir = app.path();
    fs::create_dir_all(dir.join("assets/fonts")).unwrap();
    fs::copy(
        ws.join("layout/corpus/data/flow-square.ttf"),
        dir.join("assets/fonts/square.ttf"),
    )
    .unwrap();
    fs::copy(
        ws.join("web/tests/fixtures/InterVariable.ttf"),
        dir.join("assets/fonts/inter.ttf"),
    )
    .unwrap();
    fs::write(
        dir.join("app.contract"),
        r#"font "Tiles" = "assets/fonts/square.ttf"
font "Inter":
  100 900 = "assets/fonts/inter.ttf"
component App
  state active = true
  state rows = range(80)
  view
    column width="100%" height="100%"
      row gap=4 align-items="start"
        text "One\u{d}Two" testId="normal"
        text "One\u{d}\nTwo" white-space="nowrap" testId="nowrap"
        text "One Two" testId="space"
        text "One \u{d}\n  Two" white-space="pre-line" testId="lines"
        text "One\u{d}\nTwo" white-space="pre-wrap" testId="wrap"
        text "One\nTwo" white-space="pre" testId="break"
        text "One\u{b}Two" testId="vertical"
        text "One\u{c}Two" testId="collapsed"
        text "One\u{c}Two" white-space="pre-wrap" testId="page"
        text "One\u{85}Two" testId="next"
        text "One\u{2028}Two" testId="line"
        text "One\u{2029}Two" testId="paragraph"
      row
        for w in [100, 400, 700, 900] key=w
          text "Weight" font-family="Inter" font-weight=w testId=`weight-${w}`
      row
        h4 "Conversations" testId="headline"
        h4 "Title" font-family="Inter" font-weight=700 testId="bold"
      row align-items="start"
        text "Title" role="heading" testId="fixed"
        text "Title" role=(active ? "heading" : "none") testId="computed"
      row align-items="start"
        for size in [13, 16, 24, 32] key=size
          text "Weight" font-family="Inter" font-size=size testId=`line-${size}`
      row
        image "symbol:star-fill" width=48 height=48 testId="star" aria-label="Favorite"
        input aria-label="Name" testId="name"
      list virtualized=true width="100%" height=200 testId="rows"
        for i in rows key=`r${i}`
          row width="100%" height=40 gap=8
            text "iiiii" font-family="Tiles" font-size=18 testId=`square-${i}`
            text "iiiii" font-family="Missing Face, Georgia, serif" font-size=18 font-weight=700 font-style="italic" testId=`serif-${i}`
            text "iiiii" font-family="Menlo" font-size=18 testId=`mono-${i}`
            text "iiiii" font-family="Missing Face, ui-monospace" font-size=18 testId=`fixed-${i}`
            text "Reminder" font-family="ui-rounded" font-size=18 font-weight=425 testId=`round-${i}`
            text "Incoming mail" font-family="ui-serif" font-size=21 font-weight=500 font-style="italic" testId=`book-${i}`
            text "1111111" font-family="Missing Face, system-ui" font-size=18 font-variant-numeric="tabular-nums" testId=`digits-${i}`
            text "ii0" font-family="Tiles, Menlo" font-size=18 testId=`fallback-${i}`
            text "Reminders" font-weight=425 font-size=13 testId=`system-${i}`
            text "Primary" font-family="Missing Face, system-ui" font-weight=550 font-style="italic" font-size=13 testId=`stack-${i}`
            text "\u{1f0}" font-family="Georgia" font-size=17 testId=`composed-${i}`
            text "j\u{30c}" font-family="Georgia" font-size=17 testId=`decomposed-${i}`
"#,
    ).unwrap();
    fs::write(
        dir.join("app.json"),
        serde_json::json!({
            "app":{"name":"ListFonts","id":"org.example.listfonts"},
            "host":{"macos":{"workerEngine":worker}}
        })
        .to_string(),
    )
    .unwrap();
    let out = if worker {
        "target/macos-list-fonts"
    } else {
        "target/macos-list-fonts-direct"
    };
    let fixture = include_str!("FontsWindow.swift");
    let home = build_window_fixture(
        dir,
        &ws.join(out),
        "ListFonts",
        &format!("private let expectsWorker = {worker}\n{fixture}"),
        WindowMode::Offscreen,
    );
    if worker {
        let assets = home.path().join("ListFonts.app/Contents/Resources/assets");
        fs::rename(assets.join("fonts"), assets.join("faces")).unwrap();
        std::os::unix::fs::symlink("faces", assets.join("fonts")).unwrap();
    }
    run_window(&home, "ListFonts", Some("--exact-background"));
}
